# mirror.tcl - stream the board's frame buffer over JTAG (started by tools/mirror.py under quartus_stp).
#
# Reuses the protocol procs of l5_load.tcl (everything above its "# Main" section), then loops forever:
#   P <1536 hex>      palette, 768 R,G,B bytes
#   F <frameno> <pixel hex, 32-bit words MSB first, highest word first>
# Addresses of the index buffer and palette come from the firmware frame info block (sw/fw/de10_fw.h).

set here [file dirname [file normalize [info script]]]
set fh [open [file join $here l5_load.tcl] r]; set src [read $fh]; close $fh
set script_args $quartus(args)
set quartus(args) {}
eval [string range $src 0 [expr {[string first "# Main" $src] - 1}]]

# One big request: the SDRAM side refills the read FIFO far faster than TCK drains it, so a single long scan works.
proc read_block {addr n} {
    global IR
    ld_ctrl 2
    ld_setaddr $addr
    be_ir $IR(RDREQ); be_dr 32 [format %08x $n] 0
    be_ir $IR(READ)
    set hex [be_dr [expr {$n * 32}] [string repeat 0 [expr {$n * 8}]] 1]
    set s [ld_status_wait_idle]
    if {[dict get $s flags] & 8} { return "" }
    return $hex
}

be_open
set s [ld_status]
ld_check_magic $s
# A host that was killed in the middle of a read leaves the sys side waiting for the read FIFO to drain: drain it.
if {[dict get $s flags] & 1} {
    be_ir $IR(READ); be_dr [expr {16064 * 32}] [string repeat 0 [expr {16064 * 8}]] 1
    ld_ctrl 2
    ld_status_wait_idle
}
set mb [ld_read_words 0x40000010 3]
if {[lindex $mb 0] != 0x4D303144} { be_close; fail "no frame yet (firmware frame info block empty): load and boot the game first" }
# The firmware copies a finished frame here on request (sw/fw/de10_fw.h), so the read cannot tear.
set snap 0x43808000
set pixels [expr {$snap + 16}]
set palette [lindex $mb 2]
puts "I pixels=[format 0x%08x $pixels] palette=[format 0x%08x $palette]"

# tools/mirror.py creates this file to ask for a clean stop: never stop in the middle of a read.
set stop [file join $here [lindex $script_args 0]]
set k 0
while {![file exists $stop]} {
    if {1} {   ;# every frame: DOOM swaps the whole palette on damage and pickups
        # 768 bytes starting at a byte address that may not be word aligned
        set words [ld_read_words [expr {$palette & ~3}] 193]
        binary scan [binary format iu* $words] x[expr {$palette & 3}]a768 rgb
        binary scan $rgb H* rgbhex
        puts "P $rgbhex"
    }
    set frame [lindex [ld_read_words 0xf0000004 1] 0]
    ld_setaddr $snap
    be_ir $IR(WRITE); be_dr 32 00000001 0
    ld_status_wait_idle
    set ready 0
    for {set t 0} {$t < 100 && !$ready} {incr t} { set ready [expr {[lindex [ld_read_words $snap 1] 0] == 2}] }
    if {$ready} {
        set hex [read_block $pixels 16000]
        if {$hex ne ""} { puts "F $frame $hex" }
    }
    flush stdout
    incr k
}
be_close
exit 0
