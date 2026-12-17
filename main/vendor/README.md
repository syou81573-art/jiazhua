# Vendor source provenance

`icm45686/` is copied from the existing local gripper project
`D:/project/jiazhua/vendor/icm45686/`, InvenSense/TDK basic driver version 2.1.0.
The eight supplied source/header files retain their original permission and
warranty notices. No vendor source modifications were required for this port.

Board transport, FIFO acquisition, validity checks, unit conversion and host
timestamp mapping are implemented separately in `drivers/icm45686.c`.

The CRC lookup in `drivers/paxini3025.c` comes from the existing local
`D:/project/jiazhua/src/drivers/paxini.c`, which records the provided Paxini GEN3
SPI example (20260114) as its source. It is preserved byte-for-byte because it is
not interchangeable with an arbitrary conventional CRC-8 table.
