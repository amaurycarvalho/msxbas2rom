#ifndef EMBEDDED_DEBUG_ASSETS_H_INCLUDED
#define EMBEDDED_DEBUG_ASSETS_H_INCLUDED

namespace embedded_debug_assets {
inline const char* tclMain() {
  return R"MSXDEBUGASSET(# msx-memory-capture.tcl
#
# Capture the Z80-visible RAM range C000-FFFF, optionally VRAM and a
# screenshot, then exit. Capture happens at the first configured breakpoint or,
# when no breakpoint fires, after the configured emulated-time fallback.
#
# Parameters are supplied by the launcher as openMSX user_settings:
#   msxDebugRomPath
#   msxDebugDelay
#   msxDebugScreenshotMode
#   msxDebugScreenshot
#   msxDebugVram, msxDebugVramStart, msxDebugVramLength
#   msxDebugInput, msxDebugXtstHelper, msxDebugMachine

set script_dir [file dirname [info script]]
source [file join $script_dir msx-memory-capture-procs.tcl]

puts "==== MSX Memory Debug Session ===="

if {[info exists msxDebugScreenshotMode]} {
  if {$msxDebugScreenshotMode ni {scaled raw}} {
    puts stderr "ERROR: msxDebugScreenshotMode must be 'scaled' or 'raw'."
    exit 2
  }
}

# The ROM is already inserted by -cart. Wait for startup before scheduling the
# emulated-time fallback, so the script does not race the initial machine setup.
after time 0.1 [list msx_debug_start]
)MSXDEBUGASSET";
}

inline const char* tclProcs() {
  return R"MSXDEBUGASSET(# msx-memory-capture-procs.tcl
#
# Capture procedures shared by the early breakpoint setup (-command) and the
# main capture script (-script). Sourcing this file only defines procedures; it
# never schedules anything or exits openMSX.
#
# Parameters are supplied by the launcher as openMSX user_settings:
#   msxDebugRomPath, msxDebugDelay, msxDebugScreenshotMode
#   msxDebugScreenshot, msxDebugVram, msxDebugVramStart, msxDebugVramLength
#   msxDebugInput, msxDebugXtstHelper, msxDebugMachine, msxDebugBreakpoints

proc msx_debug_user_setting {name default} {
  if {[info exists ::$name]} {
    return [set ::$name]
  }
  return $default
}

proc msx_debug_bool {value default} {
  if {$value eq ""} {
    return $default
  }
  switch -- [string tolower $value] {
    1 - true - yes - on { return 1 }
    0 - false - no - off { return 0 }
    default { return $default }
  }
}

proc msx_debug_write_metadata_file {path trigger emulated_time machine ram_size vram_start vram_size vram_physical_size screenshot screenshot_mode screenshot_bytes cpu_regs_size program_start_status program_start_entry program_start_time program_counter} {
  if {$path eq ""} {
    return
  }
  set fh [open $path w]
  puts $fh "trigger=$trigger"
  puts $fh "emulated_time=$emulated_time"
  puts $fh "machine=$machine"
  puts $fh "ram_size=$ram_size"
  puts $fh "ram_bytes=$ram_size"
  puts $fh "vram_start=$vram_start"
  puts $fh "vram_size=$vram_size"
  puts $fh "vram_bytes=$vram_size"
  puts $fh "vram_physical_size=$vram_physical_size"
  puts $fh "screenshot=$screenshot"
  puts $fh "screenshot_mode=$screenshot_mode"
  puts $fh "screenshot_bytes=$screenshot_bytes"
  puts $fh "cpu_regs=[expr {$cpu_regs_size > 0 ? 1 : 0}]"
  puts $fh "cpu_regs_bytes=$cpu_regs_size"
  puts $fh "program_start_status=$program_start_status"
  if {$program_start_entry ne ""} {
    puts $fh "program_start_entry=$program_start_entry"
  }
  if {$program_start_time ne ""} {
    puts $fh "program_start_time=$program_start_time"
  }
  if {$program_counter ne ""} {
    puts $fh "program_counter=$program_counter"
  }
  close $fh
}

proc msx_debug_byte {name offset} {
  if {[catch {debug read_block $name $offset 1} data]} {
    return -1
  }
  if {[string length $data] != 1} {
    return -1
  }
  binary scan $data cu value
  return $value
}

proc msx_debug_current_pc {} {
  set high [msx_debug_byte "CPU regs" 22]
  set low [msx_debug_byte "CPU regs" 23]
  if {$high < 0 || $low < 0} {
    return ""
  }
  return [expr {($high << 8) | $low}]
}

proc msx_debug_capture {trigger} {
  global msxDebugRomPath msxDebugScreenshotMode msxDebugCaptureDone
  global msxDebugVram msxDebugVramStart msxDebugVramLength
  global msxDebugMachine

  if {[info exists msxDebugCaptureDone] && $msxDebugCaptureDone} {
    return
  }
  set msxDebugCaptureDone 1

  # Release any joystick keys held by the input script before reading memory, so
  # a capture that exits early cannot leak a pressed host key into later runs.
  msx_debug_release_all

  set rom_path $msxDebugRomPath
  set output_dir [file dirname $rom_path]
  set base_name [file rootname [file tail $rom_path]]

  set ram_start 0xC000
  set ram_size  0x4000
  set ram_file [file join $output_dir "${base_name}.ram-c000-ffff.bin"]
  set screen_file [file join $output_dir "${base_name}.screen.png"]
  set screenshot_enabled [msx_debug_bool [msx_debug_user_setting msxDebugScreenshot 1] 1]

  puts "ROM: $rom_path"
  puts "Trigger: $trigger"
  puts "RAM range: 0xC000-0xFFFF"
  puts "RAM output: $ram_file"

  # 'Main RAM' is an openMSX debuggable exposing the CPU-addressed main RAM.
  # read_block returns the complete block as a Tcl byte string.
  if {[catch {debug read_block "Main RAM" $ram_start $ram_size} data]} {
    puts stderr "ERROR: unable to read Main RAM: $data"
    return -code error $data
  }

  if {[string length $data] != $ram_size} {
    set msg "ERROR: expected $ram_size bytes, got [string length $data]"
    puts stderr $msg
    return -code error $msg
  }

  set fh [open $ram_file wb]
  fconfigure $fh -translation binary
  puts -nonewline $fh $data
  close $fh

  set vram_mode [msx_debug_user_setting msxDebugVram ""]
  set vram_start 0
  set vram_size 0
  set vram_physical_size 0
  if {$vram_mode ne "" && [msx_debug_bool $vram_mode 0]} {
    set physical_size [debug size "physical VRAM"]
    set vram_physical_size $physical_size
    set vram_start 0
    set vram_length $physical_size

    set configured_start [msx_debug_user_setting msxDebugVramStart ""]
    set configured_length [msx_debug_user_setting msxDebugVramLength ""]
    if {$configured_start ne ""} {
      if {![string is integer -strict $configured_start] || $configured_start < 0} {
        puts stderr "ERROR: invalid VRAM start address: $configured_start"
        return -code error "invalid VRAM start address"
      }
      set vram_start $configured_start
    }
    if {$configured_length ne ""} {
      if {![string is integer -strict $configured_length] || $configured_length < 0} {
        puts stderr "ERROR: invalid VRAM length: $configured_length"
        return -code error "invalid VRAM length"
      }
      set vram_length $configured_length
    }
    if {$vram_start + $vram_length > $physical_size} {
      set msg "ERROR: VRAM range $vram_start..[expr {$vram_start + $vram_length - 1}] exceeds physical VRAM size $physical_size"
      puts stderr $msg
      return -code error $msg
    }

    if {[catch {debug read_block "physical VRAM" $vram_start $vram_length} vram]} {
      puts stderr "ERROR: unable to read physical VRAM: $vram"
      return -code error $vram
    }
    if {[string length $vram] != $vram_length} {
      set msg "ERROR: expected $vram_length VRAM bytes, got [string length $vram]"
      puts stderr $msg
      return -code error $msg
    }

    set vram_file [file join $output_dir "${base_name}.vram.bin"]
    set vf [open $vram_file wb]
    fconfigure $vf -translation binary
    puts -nonewline $vf $vram
    close $vf

    # Capture the VDP register block so callers can derive screen/table
    # addresses without hardcoding machine-specific constants.
    set regs_file [file join $output_dir "${base_name}.vdp-regs.bin"]
    if {![catch {debug read_block "VDP regs" 0 64} regs]} {
      set rf [open $regs_file wb]
      fconfigure $rf -translation binary
      puts -nonewline $rf $regs
      close $rf
    }

    set vram_size $vram_length
    puts "VRAM range: $vram_start..[expr {$vram_start + $vram_length - 1}]"
    puts "VRAM output: $vram_file"
  }

  if {$screenshot_enabled} {
    if {$msxDebugScreenshotMode eq "raw"} {
      screenshot -raw $screen_file
    } else {
      screenshot $screen_file
    }
    puts "Screenshot: $screen_file"
  }

  set cpu_regs_size 0
  set cpu_regs_enabled [msx_debug_bool [msx_debug_user_setting msxDebugCpuRegs 0] 0]
  if {$cpu_regs_enabled} {
    if {[catch {debug read_block "CPU regs" 0 26} cpu_data]} {
      puts stderr "ERROR: unable to read CPU regs: $cpu_data"
      return -code error $cpu_data
    }
    if {[string length $cpu_data] != 26} {
      set msg "ERROR: expected 26 CPU register bytes, got [string length $cpu_data]"
      puts stderr $msg
      return -code error $msg
    }
    set cpu_file [file join $output_dir "${base_name}.cpu-regs.bin"]
    set cf [open $cpu_file wb]
    fconfigure $cf -translation binary
    puts -nonewline $cf $cpu_data
    close $cf
    set cpu_regs_size 26
    puts "CPU regs output: $cpu_file"
  }

  set emulated_time [machine_info time]
  set machine_name [msx_debug_user_setting msxDebugMachine ""]
  set screenshot_bytes 0
  if {$screenshot_enabled && [file exists $screen_file]} {
    set screenshot_bytes [file size $screen_file]
  }
  set program_start_status [msx_debug_user_setting msxDebugProgramStartStatus "unavailable"]
  set program_start_entry ""
  set program_start_time ""
  if {[info exists ::msxDebugProgramStart] && $::msxDebugProgramStart eq "1"} {
    set program_start_entry [msx_debug_user_setting msxDebugProgramStartAddress ""]
    if {[info exists ::msxDebugProgramStartSeen] && $::msxDebugProgramStartSeen} {
      set program_start_status "started"
      set program_start_time $::msxDebugProgramStartTime
    } else {
      set program_start_status "not_started"
    }
  }
  set program_counter [msx_debug_current_pc]
  set metadata_file [msx_debug_user_setting msxDebugMetadataFile ""]
  msx_debug_write_metadata_file $metadata_file $trigger $emulated_time $machine_name $ram_size $vram_start $vram_size $vram_physical_size [expr {$screenshot_enabled ? 1 : 0}] $msxDebugScreenshotMode $screenshot_bytes $cpu_regs_size $program_start_status $program_start_entry $program_start_time $program_counter

  set meta_file [file join $output_dir "${base_name}.capture.txt"]
  set wants_meta 0
  foreach setting {msxDebugVram msxDebugBreakpoints msxDebugInput} {
    if {[info exists ::$setting] && [set ::$setting] ne ""} {
      set wants_meta 1
    }
  }
  if {$wants_meta} {
    msx_debug_write_metadata_file $meta_file $trigger $emulated_time $machine_name $ram_size $vram_start $vram_size $vram_physical_size [expr {$screenshot_enabled ? 1 : 0}] $msxDebugScreenshotMode $screenshot_bytes $cpu_regs_size $program_start_status $program_start_entry $program_start_time $program_counter
  }

  puts "Capture completed."
  puts "RAM bytes: [string length $data]"
  if {$vram_size} {
    puts "VRAM bytes: $vram_size"
  }

  # Remove temporary settings before terminating the emulator.
  foreach setting {
    msxDebugRomPath msxDebugDelay msxDebugScreenshotMode msxDebugScreenshot
    msxDebugVram msxDebugVramStart msxDebugVramLength msxDebugInput
    msxDebugXtstHelper msxDebugMachine msxDebugBreakpoints
    msxDebugCpuRegs msxDebugMetadataFile msxDebugProgramStart
    msxDebugProgramStartAddress msxDebugProgramStartTimeout
    msxDebugProgramStartStatus
  } {
    catch {user_setting destroy $setting}
  }

  exit
}

proc msx_debug_bp_fired {label addr} {
  msx_debug_capture "breakpoint:$label@$addr"
}

proc msx_debug_program_started {addr} {
  global msxDebugProgramStartSeen msxDebugProgramStartTime msxDebugDelay msxDebugCaptureDone

  if {[info exists msxDebugCaptureDone] && $msxDebugCaptureDone} {
    return
  }
  if {[info exists msxDebugProgramStartSeen] && $msxDebugProgramStartSeen} {
    return
  }
  set msxDebugProgramStartSeen 1
  set msxDebugProgramStartTime [machine_info time]
  if {![info exists msxDebugDelay] || $msxDebugDelay eq ""} {
    set msxDebugDelay 5
  }
  puts "Program start breakpoint reached at 0x[format %04X $addr] at emulated time $msxDebugProgramStartTime s; waiting $msxDebugDelay emulated seconds before fallback capture..."
  after time $msxDebugDelay [list msx_debug_fallback]
}

proc msx_debug_program_start_timeout {} {
  global msxDebugCaptureDone msxDebugMachine msxDebugScreenshotMode
  global msxDebugMetadataFile msxDebugProgramStartSeen

  if {[info exists msxDebugCaptureDone] && $msxDebugCaptureDone} {
    return
  }
  if {[info exists msxDebugProgramStartSeen] && $msxDebugProgramStartSeen} {
    return
  }
  set msxDebugCaptureDone 1
  msx_debug_release_all
  set emulated_time [machine_info time]
  set machine_name [msx_debug_user_setting msxDebugMachine ""]
  set program_start_entry [msx_debug_user_setting msxDebugProgramStartAddress ""]
  set program_counter [msx_debug_current_pc]
  set screenshot_mode [msx_debug_user_setting msxDebugScreenshotMode "scaled"]
  set metadata_file [msx_debug_user_setting msxDebugMetadataFile ""]
  msx_debug_write_metadata_file $metadata_file "program_start_timeout" $emulated_time $machine_name 0 0 0 0 0 $screenshot_mode 0 0 "not_started" $program_start_entry "" $program_counter
  if {$program_start_entry ne ""} {
    puts stderr "ERROR: program start breakpoint at 0x[format %04X $program_start_entry] was not reached before timeout at emulated time $emulated_time s (PC=$program_counter)"
  } else {
    puts stderr "ERROR: program start breakpoint was not reached before timeout at emulated time $emulated_time s (PC=$program_counter)"
  }
  exit 0
}

# Keyboard matrix positions for keys that do not map to a printable character.
# Each value is {row bit-mask}.
proc msx_debug_key_matrix {name} {
  switch -- [string toupper $name] {
    SPACE      { return {8 1} }
    RETURN     { return {7 128} }
    ENTER      { return {7 128} }
    BACKSPACE  { return {7 32} }
    TAB        { return {7 8} }
    ESC - ESCAPE { return {7 2} }
    UP         { return {8 32} }
    DOWN       { return {8 64} }
    LEFT       { return {8 16} }
    RIGHT      { return {8 128} }
    SHIFT      { return {6 1} }
    CTRL       { return {6 2} }
    GRAPH      { return {6 4} }
    CAPS       { return {6 8} }
    default    { return {} }
  }
}

proc msx_debug_xtst {action keysym {hold 0.1}} {
  global msxDebugXtstHelper msxDebugHeldKeys
  if {![info exists msxDebugXtstHelper] || $msxDebugXtstHelper eq ""} {
    puts stderr "WARNING: no XTEST helper configured; joystick input skipped"
    return
  }
  if {[catch {exec python3 $msxDebugXtstHelper $action $keysym $hold &} err]} {
    puts stderr "WARNING: joystick input helper failed: $err"
    return
  }
  if {![info exists msxDebugHeldKeys]} {
    set msxDebugHeldKeys [dict create]
  }
  if {$action eq "press"} {
    dict set msxDebugHeldKeys $keysym 1
  } elseif {$action eq "release"} {
    catch {dict unset msxDebugHeldKeys $keysym}
  }
}

proc msx_debug_release_all {} {
  global msxDebugHeldKeys
  if {![info exists msxDebugHeldKeys]} {
    return
  }
  foreach keysym [dict keys $msxDebugHeldKeys] {
    msx_debug_xtst release $keysym 0
  }
  set msxDebugHeldKeys [dict create]
}

proc msx_debug_press_key {name duration} {
  set position [msx_debug_key_matrix $name]
  if {[llength $position] == 2} {
    lassign $position row mask
    keymatrixdown $row $mask
    if {$duration > 0} {
      after time $duration [list msx_debug_release_key $row $mask]
    } else {
      after time 0.05 [list msx_debug_release_key $row $mask]
    }
    return
  }

  # Single printable characters are typed through openMSX's keyboard input.
  if {[string length $name] == 1} {
    type $name
    return
  }
  puts stderr "WARNING: unsupported key in input script: $name"
}

proc msx_debug_release_key {row mask} {
  catch {keymatrixup $row $mask}
}

proc msx_debug_schedule_input {} {
  global msxDebugInput

  if {![info exists msxDebugInput] || $msxDebugInput eq ""} {
    return
  }
  if {![file exists $msxDebugInput]} {
    puts stderr "WARNING: input script not found: $msxDebugInput"
    return
  }

  set fh [open $msxDebugInput r]
  set line_number 0
  while {[gets $fh line] >= 0} {
    incr line_number
    set line [string trim $line]
    if {$line eq "" || [string index $line 0] eq "#"} {
      continue
    }
    set words [regexp -all -inline {\S+} $line]
    set command [lindex $words 0]
    if {[llength $words] < 2} {
      puts stderr "WARNING: malformed input line $line_number: $line"
      continue
    }
    set when [lindex $words 1]
    if {![string is double -strict $when] || $when < 0} {
      puts stderr "WARNING: invalid input time on line $line_number: $when"
      continue
    }

    switch -- $command {
      type {
        if {![regexp {^type\s+\S+\s+(.*)$} $line -> text]} {
          puts stderr "WARNING: malformed type line $line_number: $line"
          continue
        }
        after time $when [list type $text]
      }
      key {
        set name [lindex $words 2]
        set duration 0.1
        if {[llength $words] >= 4} {
          set duration [lindex $words 3]
        }
        after time $when [list msx_debug_press_key $name $duration]
      }
      joy {
        set direction [string tolower [lindex $words 2]]
        set state [string tolower [lindex $words 3]]
        set keysym [dict get {
          left Left right Right up Up down Down
        } $direction]
        set action [expr {$state eq "down" ? "press" : "release"}]
        after time $when [list msx_debug_xtst $action $keysym 0]
      }
      joybutton {
        set button [string tolower [lindex $words 2]]
        set state [string tolower [lindex $words 3]]
        set keysym [expr {$button eq "a" ? "Control_L" : "m"}]
        set action [expr {$state eq "down" ? "press" : "release"}]
        after time $when [list msx_debug_xtst $action $keysym 0]
      }
      default {
        puts stderr "WARNING: unknown input command on line $line_number: $command"
      }
    }
  }
  close $fh
}

proc msx_debug_start {} {
  global msxDebugDelay

  if {[info exists msxDebugDelay] && $msxDebugDelay ne ""} {
    if {![string is double -strict $msxDebugDelay] || $msxDebugDelay < 0} {
      puts stderr "ERROR: invalid msxDebugDelay: $msxDebugDelay"
      exit 2
    }
  } else {
    set msxDebugDelay 5
  }

  msx_debug_schedule_input

  if {[info exists msxDebugProgramStart] && $msxDebugProgramStart eq "1"} {
    set start_timeout [msx_debug_user_setting msxDebugProgramStartTimeout 30]
    if {![string is double -strict $start_timeout] || $start_timeout <= 0} {
      puts stderr "ERROR: invalid msxDebugProgramStartTimeout: $start_timeout"
      exit 2
    }
    set program_start_entry [msx_debug_user_setting msxDebugProgramStartAddress ""]
    puts "Waiting up to $start_timeout emulated seconds for program start at 0x[format %04X $program_start_entry]..."
    after time $start_timeout [list msx_debug_program_start_timeout]
    return
  }

  puts "Waiting up to $msxDebugDelay emulated seconds for a breakpoint or fallback capture..."
  set regression_capture 0
  foreach setting {msxDebugVram msxDebugInput msxDebugBreakpoints} {
    if {[info exists ::$setting] && [set ::$setting] ne ""} {
      set regression_capture 1
    }
  }
  if {$regression_capture} {
    after time $msxDebugDelay [list msx_debug_fallback]
  } else {
    after time $msxDebugDelay [list msx_debug_capture fallback]
  }
}

proc msx_debug_fallback {} {
  # Capture at a VDP frame boundary so a fixed emulated-time fallback sees a
  # deterministic program state instead of a partially elapsed scanline/frame.
  after frame [list msx_debug_capture fallback]
}
)MSXDEBUGASSET";
}

inline const char* xtestHelper() {
  return R"MSXDEBUGASSET(#!/usr/bin/env python3
"""Send a host keyboard event to the openMSX window with XTEST.

Used by the msx-memory-debug skill to drive openMSX's keyjoystick pluggable when
an input script contains joystick events. Requires python-xlib and an X display.

Usage:
    xtest_key.py press KEY
    xtest_key.py release KEY
    xtest_key.py tap KEY [HOLD_SECONDS]
    xtest_key.py release_all
"""

import sys
import time

try:
    from Xlib import X, XK, display
    from Xlib.ext import xtest
except ImportError:  # pragma: no cover - optional host dependency
    print("WARNING: python-xlib is not installed; joystick input skipped", file=sys.stderr)
    sys.exit(0)

JOYSTICK_KEYSYMS = ("Left", "Right", "Up", "Down", "Control_L", "m")


def find_openmsx_window(disp):
    root = disp.screen().root
    stack = [root]
    while stack:
        window = stack.pop()
        try:
            name = window.get_wm_name()
            wm_class = window.get_wm_class() or ()
        except Exception:
            continue
        if name and "openmsx" in str(name).lower():
            return window
        if any("openmsx" in str(item).lower() for item in wm_class):
            return window
        try:
            stack.extend(window.query_tree().children)
        except Exception:
            continue
    return None


def focus_window(disp, window):
    try:
        window.configure(stack_mode=X.Above)
        window.set_input_focus(X.RevertToParent, X.CurrentTime)
        disp.sync()
        focused = disp.get_input_focus().focus
        if focused.id == window.id:
            return True
        # The focus may be on a child window of the same toplevel.
        parent = focused.query_tree().parent
        while parent is not None:
            if parent.id == window.id:
                return True
            parent = parent.query_tree().parent
    except Exception:
        pass
    return False


def send(disp, keysym_name, press):
    keysym = XK.string_to_keysym(keysym_name)
    if keysym == 0:
        print(f"WARNING: unknown X keysym: {keysym_name}", file=sys.stderr)
        return
    keycode = disp.keysym_to_keycode(keysym)
    event = X.KeyPress if press else X.KeyRelease
    xtest.fake_input(disp, event, keycode)
    disp.sync()


def main():
    if len(sys.argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2

    action = sys.argv[1].lower()
    disp = display.Display()

    if action == "release_all":
        for keysym_name in JOYSTICK_KEYSYMS:
            send(disp, keysym_name, False)
        return 0

    if len(sys.argv) < 3:
        print(__doc__.strip(), file=sys.stderr)
        return 2

    keysym_name = sys.argv[2]
    hold = float(sys.argv[3]) if len(sys.argv) > 3 else 0.1

    # Releases must work even after openMSX has exited: they only clear the
    # server-side key state. Presses must target openMSX, never the terminal.
    if action in {"release", "up"}:
        send(disp, keysym_name, False)
        return 0

    window = find_openmsx_window(disp)
    if window is None or not focus_window(disp, window):
        print(
            "WARNING: openMSX window not focused; keyboard event skipped",
            file=sys.stderr,
        )
        return 0

    if action in {"press", "down"}:
        send(disp, keysym_name, True)
    elif action == "tap":
        send(disp, keysym_name, True)
        time.sleep(hold)
        send(disp, keysym_name, False)
    else:
        print(f"WARNING: unknown action: {action}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
)MSXDEBUGASSET";
}

}  // namespace embedded_debug_assets

#endif  // EMBEDDED_DEBUG_ASSETS_H_INCLUDED
