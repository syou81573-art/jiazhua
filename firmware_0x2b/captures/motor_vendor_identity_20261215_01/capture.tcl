
if {([lindex [read_memory 547552 32 1] 0] & 255) != 0} {error "target became active"}
if {(([lindex [read_memory 547736 32 1] 0] >> 16) & 255) != 0} {error "motor is enabled"}
set scan [lindex [read_memory 600408 32 1] 0]
set original [lindex [read_memory 547704 32 1] 0]
write_memory 547704 32 [list [expr {$original & ~(255 << 24)}]]
set found {}
for {set i 0} {$i < 500} {incr i} {
    set end [lindex [read_memory 600408 32 1] 0]
    while {$scan != $end} {
        set slot [expr {554424 + $scan * 80}]
        set id [lindex [read_memory $slot 32 1] 0]
        if {$id == 0x0002E001} {
            set first [read_memory $slot 32 20]
            set second [read_memory $slot 32 20]
            if {$first eq $second} {set found $first; break}
        }
        set scan [expr {($scan + 1) % 32}]
    }
    if {[llength $found] > 0} {break}
    sleep 1
}
if {[llength $found] != 20} {error "No coherent identity response captured"}
return $found
