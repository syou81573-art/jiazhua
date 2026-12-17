"""Offline checks for the acceptance evidence evaluator; never opens a CAN port."""
import importlib.util
from pathlib import Path
import sys
import unittest
TOOLS=Path(__file__).resolve().parents[1]/"tools"
sys.path.insert(0,str(TOOLS))
import acceptance
from host_2b import diagnostic_keys,KEY_TYPES
class EvidenceTests(unittest.TestCase):
    def records(self,rate,count=20):
        return [dict(seq=i,time_us=round(i*1e6/rate)) for i in range(count)]
    def test_correct_cadence(self):
        for hz in (10,83.3,200,800):self.assertTrue(acceptance.rate_evidence(self.records(hz),hz)["passed"])
    def test_wrong_cadence_never_passes(self):
        self.assertFalse(acceptance.rate_evidence(self.records(100),200)["passed"])
        self.assertFalse(acceptance.rate_evidence([],200)["passed"])
    def test_missing_and_duplicate_reports_fail(self):
        data=self.records(200);del data[10]
        self.assertFalse(acceptance.rate_evidence(data,200)["passed"])
        data=self.records(200);data.insert(10,data[9])
        self.assertFalse(acceptance.rate_evidence(data,200)["passed"])
    def test_sequence_and_time_rollover(self):
        data=self.records(200)
        for row in data:row["seq"]=(row["seq"]+65530)&65535;row["time_us"]=(row["time_us"]+0xffff0000)&0xffffffff
        self.assertTrue(acceptance.rate_evidence(data,200)["passed"])
    def test_motor_report_rate_uses_host_clock_despite_repeated_source_time(self):
        for hz in (50,100):
            data=self.records(hz,round(hz*1.2))
            for row in data:row["received_us"]=2**40+row["time_us"];row["time_us"]=9000
            evidence=acceptance.rate_evidence(data,hz,"received_us")
            self.assertTrue(evidence["passed"])
            self.assertEqual(evidence["clock"],"received_us")
            self.assertAlmostEqual(evidence["observed_hz"],hz)
            self.assertFalse(acceptance.rate_evidence(data,hz)["passed"])
            self.assertFalse(acceptance.rate_evidence(data,hz*2,"received_us")["passed"])
    def test_changed_motor_feedback_requires_actual_rate_and_sequence(self):
        class Client:
            def pump(self,seconds):pass
        runner=acceptance.Acceptance.__new__(acceptance.Acceptance);runner.c=Client()
        data=self.records(50,60)
        for row in data:row.update(name="MOTOR_STATE",received_us=row["time_us"],time_us=9000,flags=1)
        runner.window=lambda seconds:(data,acceptance.Counter(),0)
        self.assertTrue(runner.motor_feedback_rate(50)["rate"]["passed"])
        with self.assertRaises(AssertionError):runner.motor_feedback_rate(100)
        del data[10]
        with self.assertRaises(AssertionError):runner.motor_feedback_rate(50)
    def test_control_results_are_observations_not_an_isolated_frequency_pass(self):
        data=[dict(cmd_submit_us=stamp,cmd_seq=seq) for stamp,seq in
              ((0xfffff000,7),(0xfffff000,7),(5904,9),(25904,12))]
        evidence=acceptance.control_observations(data,0xfffffffe,5,100000,50000)
        self.assertEqual(evidence["status"],"OBSERVED_NOT_ISOLATED")
        self.assertNotIn("passed",evidence)
        self.assertEqual(evidence["native_valid_result_delta"],7)
        self.assertEqual(evidence["visible_submissions"],3)
        self.assertEqual(evidence["visible_cmd_sequences"],3)
        self.assertEqual(evidence["visible_submit_interval_us"],dict(min=10000,median=15000,max=20000))
    def test_restored_motor_defaults_use_soft_defaults_and_known_zero(self):
        for velocity,expected in ((9,1),(.75,.75)):
            caps=dict(position_min=-3.4028234663852886e38,position_max=3.4028234663852886e38,velocity_max=velocity)
            self.assertEqual(acceptance.default_motor_config(caps),{0x22:(expected,0)})
            for zero in (0,.4,-.75):
                result=acceptance.default_motor_config(caps,zero)
                expected_range=tuple(acceptance.float32(v-acceptance.float32(zero)) for v in acceptance.DEFAULT_SOFT_RANGE)
                self.assertEqual(result,{0x20:expected_range,0x22:(expected,0)})
                evidence=acceptance.default_soft_range_evidence(result[0x20])
                self.assertFalse(evidence["user_zero_independently_verified"])
    def test_configuration_range_uses_current_soft_limits_and_stays_finite(self):
        self.assertEqual(acceptance.changed_soft_range((-1,2)),(-.699999988079071,1.7000000476837158))
        extreme=3.4028234663852886e38
        lo,hi=acceptance.changed_soft_range((-extreme,extreme))
        self.assertTrue(-extreme<lo<hi<extreme)
        for invalid in ((0,0),(2,1),(float("nan"),1),(-1,float("inf"))):
            with self.assertRaises(AssertionError):acceptance.changed_soft_range(invalid)
    def test_default_soft_range_requires_both_endpoints_to_share_translation(self):
        lo,hi=acceptance.DEFAULT_SOFT_RANGE
        for invalid in ((lo,hi+.1),(lo+.1,hi),(-3.4028234663852886e38,3.4028234663852886e38)):
            with self.assertRaises(AssertionError):acceptance.default_soft_range_evidence(invalid)
    def test_capability_mapping_complete(self):
        self.assertEqual(set(acceptance.CAP_KEYS),set(range(0x40,0x49)))
        self.assertEqual(sum(len(v) for v in acceptance.CAP_KEYS.values()),12)
    def test_all_input_output_diagnostics_present(self):
        keys=set(diagnostic_keys())
        for base in (0x100,0x110,0x1d0,0x1e0,0x1f0,0x200,0x210,0x220):self.assertTrue(set(range(base,base+10))<=keys)
        for base in (0x120,0x130,0x140,0x150,0x160,0x170,0x180,0x190,0x1a0,0x1b0,0x1c0):self.assertTrue(set(range(base,base+4))<=keys)
    def test_float_comparison_uses_wire_precision(self):
        self.assertTrue(acceptance.equivalent((.1,0),(.10000000149011612,0),1))
        self.assertFalse(acceptance.equivalent((.1,0),(.11,0),1))
    def test_truthful_zero_diagnostic_is_reported_without_failing_query(self):
        class Client:
            node=1
            def identity(self):return dict(version=43,node=1,identity_valid_mask=1)
            def caps(self):return {name:0 for names in acceptance.CAP_KEYS.values() for name in names}
            def synchronize(self):return dict(t1=1,t2=2,t3=3)
            def read_config(self,key):return dict(status=0,value0=0,value1=0)
        runner=acceptance.Acceptance.__new__(acceptance.Acceptance);runner.c=Client()
        evidence=runner.queries_and_diagnostics()
        self.assertEqual(evidence["input_coverage"]["zero_input_keys"],[f"0x{k:04X}" for k in range(0x100,0x10a)])
        self.assertEqual(evidence["read_count"],len(diagnostic_keys()))
        runner.c.read_config=lambda key:dict(status=8,value0=0,value1=0)
        with self.assertRaises(AssertionError):runner.queries_and_diagnostics()
if __name__=="__main__":unittest.main()
