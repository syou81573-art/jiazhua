import importlib.util
from pathlib import Path
import struct
import sys
import unittest
from unittest.mock import patch

SPEC=importlib.util.spec_from_file_location("host_2b",Path(__file__).resolve().parents[1]/"tools/host_2b.py")
h=importlib.util.module_from_spec(SPEC);sys.modules[SPEC.name]=h;SPEC.loader.exec_module(h)

class CodecTests(unittest.TestCase):
    def test_official_imu(self):
        p=bytes.fromhex("2B01010040420F0040420F00807BE1FF3AA39500A086010000000000C0F2FCFFC4097F00010000000019000020000000")
        d=h.decode(h.Frame(0x241,p))
        self.assertEqual(d["acceleration"],[1,-2,9.80665]);self.assertEqual(d["source_sample_seq"],6400)
        self.assertEqual(d["new_sample_count"],32);self.assertEqual(d["temperature"],25)

    def test_official_force(self):
        p=bytes.fromhex("2B01010040420F000000803F000000C0000060400000003E000080BE0000003FE803000001000000050000003F000000")
        d=h.decode(h.Frame(0x201,p));self.assertEqual(d["force"],(1,-2,3.5));self.assertEqual(d["torque"],(.125,-.25,.5))

    def test_report_rate_with_repeated_sample_timestamp(self):
        p=bytearray.fromhex("2B01010040420F0040420F00807BE1FF3AA39500A086010000000000C0F2FCFFC4097F00010000000019000020000000")
        with patch.object(h,"Adapter",return_value=None): client=h.Client()
        for i in range(10):
            struct.pack_into("H",p,2,i)
            with patch.object(h.time,"monotonic_ns",return_value=(1000000+i*5000)*1000):
                client.on_line(h.Frame(0x241,bytes(p)).slcan())
        rates=client.summary()["rates"]["IMU"]
        self.assertEqual(rates["received_hz"],200)
        self.assertEqual(rates["generation_hz"],200)
        self.assertIsNone(rates["sample_timestamp_hz"])

    def test_heartbeat_bitfields(self):
        p=struct.pack("<BBHIIIBBH",43,0,1,1000,42,1,255,0x0D,0)
        d=h.decode(h.Frame(0x161,p));self.assertEqual(d["runtime_state"],1)
        self.assertTrue(d["stop_confirmed"]);self.assertTrue(d["control_allowed"])

    def test_builders(self):
        self.assertEqual(h.query_request(0x400,1,1).data.hex(),"0000010000000000")
        p=h.position_request(.2,1,2,2,1,3)
        self.assertEqual(p.data[16:32].hex(),"cdcc4c3e0000803f0000004000000040")
        action=h.action_request(3,10,11,99,seq=4)
        self.assertEqual(struct.unpack_from("<I",action.data,20)[0],0)
        c=h.config_request(8,seq=7,operation=2,revision=3,value0=200000,value1=200000,boot_id=8,action_id=9)
        self.assertEqual(struct.unpack_from("<HBBIIIII",c.data,8),(8,2,3,3,200000,200000,8,9))
        self.assertEqual(h.Frame.parse_slcan(c.slcan()).data,c.data)
        with self.assertRaises(ValueError):h.Frame.parse_slcan("b161B00")

    def tactile(self,seq=1,stamp=1000000):
        raw=bytearray(struct.pack("<4I4BHBB",999000,999100,999200,999300,33,33,33,33,1,0,0))
        for n,center in ((77,38),(52,26)):
            for j in range(n):raw.extend(struct.pack("<bbB",j-center,center-j,j))
        raw.extend(struct.pack("<bbBbbB",2,-3,10,-4,5,20));raw.extend(bytes(15))
        return [h.decode(h.Frame(0x701,struct.pack("<BBHIBB",43,33,seq,stamp,i,8)+raw[i*54:i*54+54],received_us=100+i)) for i in range(8)]

    def test_tactile_official_pattern_out_of_order(self):
        frames=self.tactile();r=h.Reassembler()
        self.assertEqual(frames[0]["raw"][:32],"2b21010040420f000008583e0f00bc3e")
        result=None
        for i in (7,4,2,0,6,1,3,5):result=r.feed(frames[i])
        self.assertEqual(result["points_3025"][76],(38,-38,76))
        self.assertEqual(result["points_2015"][51],(25,-25,51))
        self.assertEqual(result["force_2015"],(-4,5,20))
        self.assertIsNone(r.feed(frames[0]))

    def test_conflict_and_boot_flush(self):
        frames=self.tactile();r=h.Reassembler();r.feed(frames[0]);bad=dict(frames[0]);bad["payload"]="ff"+bad["payload"][2:]
        with self.assertRaises(ValueError):r.feed(bad)
        for f in frames:self.assertIsNone(r.feed(f))
        r=h.Reassembler();r.feed(dict(base=0x160,node=1,boot_id=10,received_us=1));r.feed(frames[0])
        r.feed(dict(base=0x160,node=1,boot_id=11,received_us=110));self.assertFalse(r.pending)
        for f in frames[1:]:self.assertIsNone(r.feed(f))

if __name__=="__main__":unittest.main()
