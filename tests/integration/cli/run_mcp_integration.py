#!/usr/bin/env python3
"""End-to-end MCP stdio integration test for msxbas2rom."""

import json
import os
import re
import select
import subprocess
import sys
import tempfile
from pathlib import Path

APP = os.environ.get("APP_PATH", "../../bin/Release/msxbas2rom")
META = {
    "io.modelcontextprotocol/protocolVersion": "2026-07-28",
    "io.modelcontextprotocol/clientCapabilities": {},
}


class CheckFailure(Exception):
    pass


def check(condition, message):
    if not condition:
        raise CheckFailure(message)


def send_request(process, method, params, request_id):
    message = {
        "jsonrpc": "2.0",
        "id": request_id,
        "method": method,
        "params": params,
    }
    process.stdin.write(json.dumps(message) + "\n")
    process.stdin.flush()


def read_response(process, request_id, timeout=15):
    ready, _, _ = select.select([process.stdout], [], [], timeout)
    check(bool(ready), f"Timed out waiting for response id {request_id}")
    line = process.stdout.readline()
    check(bool(line), f"Unexpected EOF waiting for response id {request_id}")
    line = line.rstrip("\r\n")
    try:
        response = json.loads(line)
    except json.JSONDecodeError as exc:
        raise CheckFailure(f"Non-JSON stdout line: {line!r}: {exc}")
    check(response.get("jsonrpc") == "2.0",
          f"Invalid JSON-RPC envelope: {response!r}")
    check(response.get("id") == request_id,
          f"Unexpected response id: {response.get('id')!r}")
    return response


def request(process, method, params, request_id):
    params = dict(params)
    params["_meta"] = META
    send_request(process, method, params, request_id)
    return read_response(process, request_id)


def call_tool(process, name, arguments, request_id):
    return request(process, "tools/call",
                   {"name": name, "arguments": arguments}, request_id)


def check_no_network_sockets(pid):
    fd_dir = Path("/proc") / str(pid) / "fd"
    if not fd_dir.exists():
        return
    sockets = []
    for entry in fd_dir.iterdir():
        try:
            target = os.readlink(entry)
        except OSError:
            continue
        if target.startswith("socket:["):
            sockets.append(target)
    check(not sockets, f"MCP server opened network socket(s): {sockets}")


STUB_OPENMSX = r'''#!/usr/bin/env python3
import os
import re
import sys
from pathlib import Path

args = sys.argv[1:]
values = {}
i = 0
while i < len(args):
    if args[i] in ("-setting", "-cart", "-machine", "-command") and i + 1 < len(args):
        values[args[i]] = args[i + 1]
        i += 2
    else:
        i += 1

rom = Path(values["-cart"])
settings = Path(values["-setting"])
machine = values.get("-machine", "Sharp_HB-8000_1.2")
run_dir = settings.parent
rom_dir = rom.parent
base = rom.stem
command = values.get("-command", "")
match = re.match(r'^source "(.*)"$', command)
if match:
    config = Path(match.group(1).replace('\\"', '"').replace("\\\\", "\\"))
    if config.is_file():
        config_text = config.read_text(encoding="utf-8")
        if "msxDebugMetadataFile" not in config_text:
            print("ERROR: config missing metadata setting", file=sys.stderr)
            sys.exit(3)
else:
    print("ERROR: missing source command", file=sys.stderr)
    sys.exit(3)

ram = bytearray(16384)
ram[0] = 0x11
ram[1] = 0x22
(rom_dir / f"{base}.ram-c000-ffff.bin").write_bytes(bytes(ram))
(rom_dir / f"{base}.screen.png").write_bytes(b"\x89PNG\r\n\x1a\n")
(rom_dir / f"{base}.vram.bin").write_bytes(bytes([0x33]) * 16)
(rom_dir / f"{base}.vdp-regs.bin").write_bytes(bytes(64))
(rom_dir / f"{base}.cpu-regs.bin").write_bytes(bytes(range(1, 27)))
if base == "timeout":
    metadata = (
        "trigger=program_start_timeout\n"
        "emulated_time=2.75\n"
        f"machine={machine}\n"
        "program_start_status=not_started\n"
        "program_start_entry=16400\n"
        "program_counter=4660\n"
    )
elif base == "breakpoint":
    metadata = (
        "trigger=breakpoint:END@32768\n"
        "emulated_time=1.5\n"
        f"machine={machine}\n"
        "ram_size=16384\n"
        "vram_start=0\n"
        "vram_size=16\n"
        "vram_physical_size=16\n"
        "screenshot=1\n"
        "screenshot_mode=scaled\n"
        "cpu_regs=1\n"
        "program_start_status=not_started\n"
        "program_start_entry=16400\n"
    )
elif base == "plain":
    metadata = (
        "trigger=fallback\n"
        "emulated_time=1.5\n"
        f"machine={machine}\n"
        "ram_size=16384\n"
        "vram_start=0\n"
        "vram_size=16\n"
        "vram_physical_size=16\n"
        "screenshot=1\n"
        "screenshot_mode=scaled\n"
        "cpu_regs=1\n"
    )
else:
    metadata = (
        "trigger=fallback\n"
        "emulated_time=1.5\n"
        f"machine={machine}\n"
        "ram_size=16384\n"
        "vram_start=0\n"
        "vram_size=16\n"
        "vram_physical_size=16\n"
        "screenshot=1\n"
        "screenshot_mode=scaled\n"
        "cpu_regs=1\n"
        "program_start_status=started\n"
        "program_start_entry=16400\n"
        "program_start_time=0.5\n"
    )
(run_dir / "metadata.txt").write_text(metadata, encoding="utf-8")
print("stub openmsx stdout")
print("stub openmsx stderr", file=sys.stderr)
'''


def run():
    if not os.path.isfile(APP) or not os.access(APP, os.X_OK):
        raise CheckFailure(f"release binary not found or not executable: {APP}")

    with tempfile.TemporaryDirectory(
            prefix="msxbas2rom_mcp_integration_") as directory, \
            tempfile.TemporaryDirectory(
                prefix="msxbas2rom_mcp_stub_") as stub_directory:
        workspace = Path(directory)
        source = workspace / "program.bas"
        source.write_text('10 PRINT "HI"\n20 END\n', encoding="utf-8")
        (workspace / "notes.txt").write_text("alpha\nbeta\n",
                                             encoding="utf-8")
        stub_path = Path(stub_directory) / "stub_openmsx.py"
        stub_path.write_text(STUB_OPENMSX, encoding="utf-8")
        config_path = Path(stub_directory) / "mcp-config.json"
        config_path.write_text(json.dumps({
            "version": 1,
            "tools": {
                "openmsx": {
                    "executable": sys.executable,
                    "args": [str(stub_path)],
                }
            },
        }), encoding="utf-8")
        env = os.environ.copy()
        for name in ("OPENMSX_EXECUTABLE", "OPENMSX_ARGS",
                     "OPENMSX_FLATPAK_APP", "MSX_DEBUG_SETTINGS"):
            env.pop(name, None)

        missing_config = Path(stub_directory) / "missing-config.json"
        malformed_config = Path(stub_directory) / "malformed-config.json"
        malformed_config.write_text("{", encoding="utf-8")
        schema_config = Path(stub_directory) / "schema-config.json"
        schema_config.write_text(json.dumps({
            "version": 1,
            "tools": {"openmsx": {"unknown": True}},
        }), encoding="utf-8")
        conflict_config = Path(stub_directory) / "conflict-config.json"
        conflict_config.write_text(json.dumps({
            "version": 1,
            "tools": {
                "openmsx": {
                    "flatpakApp": "org.openmsx.openMSX",
                    "args": ["-ext"],
                }
            },
        }), encoding="utf-8")

        invalid_config_cases = [
            (missing_config, "Cannot read MCP configuration file",
             "missing config"),
            (malformed_config, "Malformed JSON configuration",
             "malformed config"),
            (schema_config, "tools.openmsx.unknown", "schema config"),
            (conflict_config, "cannot be combined", "Flatpak conflict"),
        ]
        for invalid_path, expected_error, label in invalid_config_cases:
            result = subprocess.run(
                [APP, "--mcp", "--workspace", str(workspace),
                 "--mcp-config", str(invalid_path)],
                input="",
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                timeout=15,
                env=env,
            )
            check(result.returncode != 0,
                  f"{label}: expected non-zero startup exit, "
                  f"got {result.returncode}")
            check(expected_error in result.stderr,
                  f"{label}: stderr missing {expected_error!r}: "
                  f"{result.stderr!r}")
            check(result.stdout == "",
                  f"{label}: unexpected startup stdout: {result.stdout!r}")

        outside_mcp = subprocess.run(
            [APP, "--mcp-config", str(config_path)],
            input="",
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            timeout=15,
            env=env,
        )
        check(outside_mcp.returncode != 0,
              "outside MCP mode: expected non-zero exit")
        check("--mcp-config requires --mcp" in
              outside_mcp.stdout + outside_mcp.stderr,
              f"outside MCP mode: missing diagnostic: "
              f"{outside_mcp.stdout!r} {outside_mcp.stderr!r}")

        process = subprocess.Popen(
            [APP, "--mcp", "--workspace", str(workspace),
             "--mcp-config", str(config_path)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            bufsize=1,
            env=env,
        )

        seen_lines = []
        try:
            discover = request(process, "server/discover", {}, 1)
            check("result" in discover, f"discover failed: {discover!r}")
            versions = discover["result"].get("supportedVersions", [])
            check("2026-07-28" in versions,
                  f"discover missing protocol version: {discover!r}")

            tools = request(process, "tools/list", {}, 2)
            check("result" in tools, f"tools/list failed: {tools!r}")
            tool_list = tools["result"]["tools"]
            tool_names = {tool["name"] for tool in tool_list}
            check(len(tool_list) == 28,
                  f"unexpected tool count: {len(tool_list)}")
            for expected in ("compile_program", "get_symbols", "get_line",
                             "get_compiler_reference",
                             "set_line", "search_source", "get_tiny_sprite",
                             "write_tiny_sprite", "edit_tiny_sprite",
                             "get_mtf_palette", "write_mtf_palette",
                             "edit_mtf_palette", "get_mtf_tileset",
                             "write_mtf_tileset", "edit_mtf_tileset",
                             "get_mtf_supertiles", "write_mtf_supertiles",
                             "edit_mtf_supertiles", "get_mtf_map",
                             "write_mtf_map", "edit_mtf_map"):
                check(expected in tool_names,
                      f"tools/list missing {expected}: {sorted(tool_names)}")

            compiled = call_tool(process, "compile_program",
                                 {"path": "program.bas",
                                  "symbols": "symbol"}, 3)
            structured = compiled["result"]["structuredContent"]
            check(structured.get("ok") is True,
                  f"compile_program failed: {compiled!r}")
            compilation_id = structured.get("compilationId", "")
            check(bool(compilation_id), "compile_program omitted compilationId")
            check((workspace / "program.rom").is_file(),
                  "compile_program did not write program.rom")
            check((workspace / "program.symbol").is_file(),
                  "compile_program did not write program.symbol")
            entry_address = structured.get("artifact", {}).get(
                "entryAddress", 0)
            check(0x4000 <= entry_address <= 0x7FFF,
                  f"compile_program artifact missing entryAddress: "
                  f"{compiled!r}")
            program_rom_bytes = (workspace / "program.rom").read_bytes()
            (workspace / "timeout.rom").write_bytes(program_rom_bytes)
            (workspace / "breakpoint.rom").write_bytes(program_rom_bytes)
            plain_rom = bytearray(0x4000)
            plain_rom += b"AB" + bytes([0x18, 0x40]) + bytes(6)
            plain_rom += b"MSXB2R" + b"payload"
            (workspace / "plain.rom").write_bytes(bytes(plain_rom))

            symbols = call_tool(process, "get_symbols",
                                {"compilationId": compilation_id,
                                 "pageSize": 2}, 4)
            symbols_structured = symbols["result"]["structuredContent"]
            check(symbols_structured.get("ok") is True,
                  f"get_symbols failed: {symbols!r}")

            line = call_tool(process, "get_line",
                             {"path": "program.bas", "line": 1}, 5)
            line_structured = line["result"]["structuredContent"]
            check(line_structured.get("ok") is True,
                  f"get_line failed: {line!r}")
            revision = line_structured["revision"]

            updated = call_tool(process, "set_line",
                                {"path": "program.bas", "line": 1,
                                 "text": '15 PRINT "HELLO"',
                                 "expectedRevision": revision}, 6)
            updated_structured = updated["result"]["structuredContent"]
            check(updated_structured.get("ok") is True,
                  f"set_line failed: {updated!r}")

            stale = call_tool(process, "get_symbols",
                              {"compilationId": compilation_id}, 7)
            stale_structured = stale["result"]["structuredContent"]
            check(stale_structured.get("motivo") == "compilation_stale",
                  f"expected stale snapshot: {stale!r}")

            search = call_tool(process, "search_source",
                               {"path": ".", "pattern": "HELLO",
                                "ignoreCase": True}, 8)
            search_structured = search["result"]["structuredContent"]
            check(search_structured.get("ok") is True,
                  f"search_source failed: {search!r}")
            check(len(search_structured.get("matches", [])) >= 1,
                  f"search_source returned no matches: {search!r}")

            raw_tcl = call_tool(process, "capture_msx_memory",
                                {"path": "program.rom",
                                 "breakpoints": [{
                                     "address": 32768,
                                     "condition": "[pc_in_slot X X 2]",
                                 }]}, 9)
            raw_structured = raw_tcl["result"]["structuredContent"]
            check(raw_tcl["result"].get("isError") is not True,
                  f"raw Tcl condition should be a recoverable validation "
                  f"error: {raw_tcl!r}")
            check(raw_structured.get("ok") is False and
                  raw_structured.get("motivo") == "invalid_arguments",
                  f"raw Tcl condition was not rejected: {raw_tcl!r}")

            capture = call_tool(process, "capture_msx_memory", {
                "path": "program.rom",
                "delaySeconds": 1.5,
                "screenshot": True,
                "screenshotMode": "scaled",
                "vram": True,
                "includeCpuRegisters": True,
                "breakpoints": [{
                    "label": "END",
                    "address": 32768,
                    "condition": {"kind": "pcInSlot", "block": 2},
                }],
                "input": [{
                    "time": 0.5,
                    "kind": "key",
                    "key": "RETURN",
                    "duration": 0.05,
                }],
            }, 10)
            capture_structured = capture["result"]["structuredContent"]
            check(capture_structured.get("ok") is True,
                  f"capture_msx_memory failed: {capture!r}")
            capture_id = capture_structured.get("captureId", "")
            check(bool(capture_id),
                  "capture_msx_memory omitted captureId")
            check(capture_structured.get("trigger") == "fallback",
                  f"unexpected capture trigger: {capture_structured!r}")
            check(capture_structured.get("programStart", {}).get("status") ==
                  "started",
                  f"unexpected program start status: {capture_structured!r}")
            check((workspace / "program.ram-c000-ffff.bin").is_file(),
                  "capture_msx_memory did not write RAM artifact")
            check((workspace / "program.screen.png").is_file(),
                  "capture_msx_memory did not write screenshot")
            check(not any(p.name.startswith(".msx-memory-debug-")
                          for p in workspace.iterdir()),
                  "capture temporary run directory was not cleaned")

            timeout_capture = call_tool(process, "capture_msx_memory", {
                "path": "timeout.rom",
                "delaySeconds": 0.5,
                "programStartTimeoutSeconds": 5,
            }, 100)
            timeout_structured = timeout_capture["result"]["structuredContent"]
            check(timeout_capture["result"].get("isError") is not True,
                  f"program start timeout should be recoverable: "
                  f"{timeout_capture!r}")
            check(timeout_structured.get("ok") is False and
                  timeout_structured.get("motivo") ==
                  "program_start_timeout",
                  f"unexpected program start timeout: "
                  f"{timeout_capture!r}")
            timeout_detail = timeout_structured.get("detalhe", "")
            check("2.75s" in timeout_detail and "0x1234" in timeout_detail and
                  "0x4010" in timeout_detail,
                  f"timeout diagnostic missing context: {timeout_capture!r}")
            check("programStartTimeoutSeconds" in timeout_structured.get(
                "dica", ""),
                  f"timeout hint missing guidance: {timeout_capture!r}")

            breakpoint_capture = call_tool(process, "capture_msx_memory", {
                "path": "breakpoint.rom",
                "delaySeconds": 0.5,
                "breakpoints": [{"label": "END", "address": 32768}],
            }, 101)
            breakpoint_structured = breakpoint_capture["result"][
                "structuredContent"]
            check(breakpoint_structured.get("ok") is True,
                  f"explicit breakpoint capture failed: "
                  f"{breakpoint_capture!r}")
            check(breakpoint_structured.get("trigger") ==
                  "breakpoint:END@32768",
                  f"explicit breakpoint trigger changed: "
                  f"{breakpoint_capture!r}")
            check(breakpoint_structured.get("programStart", {}).get(
                "status") == "not_started",
                  f"unexpected explicit breakpoint program start: "
                  f"{breakpoint_capture!r}")

            plain_capture = call_tool(process, "capture_msx_memory", {
                "path": "plain.rom",
                "delaySeconds": 0.5,
            }, 102)
            plain_structured = plain_capture["result"]["structuredContent"]
            check(plain_structured.get("ok") is True,
                  f"plain header capture failed: {plain_capture!r}")
            check(plain_structured.get("programStart", {}).get("status") ==
                  "not_started",
                  f"plain header program start status: {plain_capture!r}")
            check(plain_structured.get("programStart", {}).get(
                "entryAddress") == 16408,
                  f"plain page-offset header was not detected: "
                  f"{plain_capture!r}")

            ram = call_tool(process, "read_msx_memory", {
                "captureId": capture_id,
                "region": "ram",
                "address": 0xC000,
                "length": 2,
            }, 11)
            ram_structured = ram["result"]["structuredContent"]
            check(ram_structured.get("ok") is True,
                  f"read_msx_memory RAM failed: {ram!r}")
            check(ram_structured.get("hex") == "1122",
                  f"unexpected RAM slice: {ram_structured!r}")

            cpu = call_tool(process, "read_msx_memory", {
                "captureId": capture_id,
                "region": "cpuRegs",
            }, 12)
            cpu_structured = cpu["result"]["structuredContent"]
            check(cpu_structured.get("ok") is True,
                  f"read_msx_memory CPU regs failed: {cpu!r}")
            check(cpu_structured.get("registers", {}).get("A") == 2,
                  f"unexpected CPU registers: {cpu_structured!r}")

            screenshot = call_tool(process, "get_msx_screenshot",
                                   {"captureId": capture_id}, 13)
            screenshot_result = screenshot["result"]
            check(screenshot_result.get("isError") is not True,
                  f"get_msx_screenshot failed: {screenshot!r}")
            check(screenshot_result["structuredContent"].get("mimeType") ==
                  "image/png",
                  f"unexpected screenshot metadata: {screenshot!r}")
            content = screenshot_result.get("content", [])
            check(len(content) == 2 and content[1].get("type") == "image"
                  and content[1].get("mimeType") == "image/png"
                  and bool(content[1].get("data")),
                  f"screenshot image content missing: {screenshot!r}")

            sprite_rows = ["." * 16 for _ in range(16)]
            sprite_rows[0] = "1.......2......."
            sprite_args = {
                "path": "hero.spr",
                "type": "msx1",
                "slots": [{"rows": sprite_rows}],
            }
            sprite_written = call_tool(process, "write_tiny_sprite",
                                       sprite_args, 30)
            sprite_structured = sprite_written["result"]["structuredContent"]
            check(sprite_structured.get("ok") is True,
                  f"write_tiny_sprite failed: {sprite_written!r}")
            check(sprite_structured.get("slotCount") == 1 and
                  sprite_structured.get("hardwarePatterns") == 2,
                  f"unexpected sprite write result: {sprite_written!r}")
            sprite_revision = sprite_structured.get("revision", "")
            check(bool(sprite_revision), "write_tiny_sprite omitted revision")
            check((workspace / "hero.spr").is_file(),
                  "write_tiny_sprite did not write hero.spr")
            check((workspace / "hero.spr").read_text(
                      encoding="utf-8").startswith(
                          "!type\nmsx1\n#Slot 0\n"),
                  "write_tiny_sprite did not emit canonical text")

            sprite_read = call_tool(process, "get_tiny_sprite",
                                    {"path": "hero.spr"}, 31)
            read_structured = sprite_read["result"]["structuredContent"]
            check(read_structured.get("ok") is True,
                  f"get_tiny_sprite failed: {sprite_read!r}")
            check(read_structured.get("type") == "msx1" and
                  read_structured.get("slotCount") == 1 and
                  read_structured.get("hardwarePatterns") == 2 and
                  read_structured.get("patternLimit") == 64,
                  f"unexpected sprite read result: {sprite_read!r}")
            check(read_structured["slots"][0]["rows"][0] ==
                  "1.......2.......",
                  f"unexpected sprite rows: {sprite_read!r}")
            check(read_structured["slots"][0]["colors"] == ["1", "2"],
                  f"unexpected sprite colors: {sprite_read!r}")

            changed_rows = ["." * 16 for _ in range(16)]
            changed_rows[0] = "3..............."
            sprite_edited = call_tool(process, "edit_tiny_sprite", {
                "path": "hero.spr",
                "expectedRevision": sprite_revision,
                "operation": {
                    "kind": "setSlot",
                    "index": 0,
                    "rows": changed_rows,
                },
            }, 32)
            edited_structured = sprite_edited["result"]["structuredContent"]
            check(edited_structured.get("ok") is True,
                  f"edit_tiny_sprite failed: {sprite_edited!r}")
            edited_revision = edited_structured.get("revision", "")
            check(edited_revision and edited_revision != sprite_revision,
                  f"edit_tiny_sprite did not update revision: {sprite_edited!r}")
            check((workspace / "hero.spr").read_text(
                      encoding="utf-8").find("3...............") != -1,
                  "edit_tiny_sprite did not persist rows")

            existing = call_tool(process, "write_tiny_sprite", sprite_args,
                                 33)
            check(existing["result"]["structuredContent"].get("motivo") ==
                  "file_exists",
                  f"write_tiny_sprite did not require revision: {existing!r}")

            stale_edit = call_tool(process, "edit_tiny_sprite", {
                "path": "hero.spr",
                "expectedRevision": sprite_revision,
                "operation": {"kind": "deleteSlot", "index": 0},
            }, 34)
            check(stale_edit["result"]["structuredContent"].get("motivo") ==
                  "revision_mismatch",
                  f"edit_tiny_sprite did not reject stale revision: {stale_edit!r}")

            overflow_slots = []
            for _ in range(5):
                overflow_rows = ["." * 16 for _ in range(16)]
                overflow_rows[0] = "123456789ABCDEF."
                overflow_slots.append({"rows": overflow_rows})
            overflow = call_tool(process, "write_tiny_sprite", {
                "path": "overflow.spr",
                "type": "msx1",
                "slots": overflow_slots,
            }, 35)
            check(overflow["result"]["structuredContent"].get("motivo") ==
                  "pattern_overflow",
                  f"write_tiny_sprite accepted overflow: {overflow!r}")
            check(not (workspace / "overflow.spr").exists(),
                  "overflow write created a file")

            (workspace / "bad.spr").write_text(
                "!type\nmsx1\n#Slot 0\n", encoding="utf-8")
            bad_read = call_tool(process, "get_tiny_sprite",
                                 {"path": "bad.spr"}, 36)
            check(bad_read["result"]["structuredContent"].get("motivo") ==
                  "invalid_tiny_sprite",
                  f"get_tiny_sprite accepted malformed file: {bad_read!r}")

            sprite_program = workspace / "sprite_program.bas"
            sprite_program.write_text(
                'FILE "hero.spr"\n'
                "10 SCREEN 2,2,0\n"
                "20 SPRITE LOAD 0\n"
                "30 END\n",
                encoding="utf-8",
            )
            sprite_compile = call_tool(process, "compile_program", {
                "path": "sprite_program.bas",
                "symbols": "none",
            }, 37)
            sprite_compiled_structured = \
                sprite_compile["result"]["structuredContent"]
            check(sprite_compiled_structured.get("ok") is True,
                  f"compiling authored sprite failed: {sprite_compile!r}")
            sprite_compilation_id = sprite_compiled_structured.get(
                "compilationId", "")
            check(bool(sprite_compilation_id),
                  "sprite compile omitted compilationId")
            check((workspace / "sprite_program.rom").is_file(),
                  "sprite compile did not write a ROM")

            sprite_debug = call_tool(process, "get_compilation_debug", {
                "compilationId": sprite_compilation_id,
                "pageSize": 1,
            }, 38)
            sprite_debug_structured = \
                sprite_debug["result"]["structuredContent"]
            check(sprite_debug_structured.get("ok") is True,
                  f"get_compilation_debug failed: {sprite_debug!r}")
            resource_entries = sprite_debug_structured.get("resources", [])
            matching_resources = [
                entry for entry in resource_entries
                if entry.get("path") == "hero.spr"
            ]
            check(len(matching_resources) == 1,
                  f"sprite resource missing from map: {sprite_debug!r}")
            sprite_resource = matching_resources[0]
            check(sprite_resource.get("index") == 0 and
                  sprite_resource.get("packed") is True and
                  sprite_resource.get("packedSize", 0) > 0 and
                  sprite_resource.get("unpackedSize", 0) > 0,
                  f"unexpected sprite resource entry: {sprite_resource!r}")

            mtf_colors = [
                {"r": i % 8, "g": (i + 1) % 8, "b": (i + 2) % 8}
                for i in range(16)
            ]
            mtf_tile_row = [{"bits": "00000000", "fg": 0, "bg": 0}
                            for _ in range(8)]
            mtf_tile_row[0] = {"bits": "10100000", "fg": 1, "bg": 2}
            mtf_tiles = []
            for _ in range(2):
                mtf_tiles.append({"rows": mtf_tile_row})

            mtf_palette = call_tool(process, "write_mtf_palette", {
                "path": "gfx.SC4Pal",
                "colors": mtf_colors,
            }, 40)
            mtf_palette_structured = \
                mtf_palette["result"]["structuredContent"]
            check(mtf_palette_structured.get("ok") is True,
                  f"write_mtf_palette failed: {mtf_palette!r}")
            check(mtf_palette_structured.get("colorCount") == 16,
                  f"unexpected palette metadata: {mtf_palette!r}")
            mtf_palette_revision = mtf_palette_structured.get("revision", "")
            check(bool(mtf_palette_revision),
                  "write_mtf_palette omitted revision")
            check((workspace / "gfx.SC4Pal").is_file() and
                  (workspace / "gfx.SC4Pal").stat().st_size == 52,
                  "write_mtf_palette did not write canonical 52 bytes")

            mtf_tileset = call_tool(process, "write_mtf_tileset", {
                "path": "gfx.SC4Tiles",
                "tileCount": 2,
                "tileLimit": 2,
                "tiles": mtf_tiles,
            }, 41)
            mtf_tileset_structured = \
                mtf_tileset["result"]["structuredContent"]
            check(mtf_tileset_structured.get("ok") is True,
                  f"write_mtf_tileset failed: {mtf_tileset!r}")

            mtf_super = call_tool(process, "write_mtf_supertiles", {
                "path": "gfx.SC4Super",
                "count": 2,
                "gridWidth": 1,
                "gridHeight": 1,
                "limit": 2,
                "supertiles": [{"grid": [[0]]}, {"grid": [[1]]}],
            }, 42)
            mtf_super_structured = mtf_super["result"]["structuredContent"]
            check(mtf_super_structured.get("ok") is True,
                  f"write_mtf_supertiles failed: {mtf_super!r}")
            check(mtf_super_structured.get("count") == 2,
                  f"unexpected supertile metadata: {mtf_super!r}")

            mtf_map = call_tool(process, "write_mtf_map", {
                "path": "gfx.SC4Map",
                "width": 2,
                "height": 1,
                "rows": [[0, 1]],
            }, 43)
            mtf_map_structured = mtf_map["result"]["structuredContent"]
            check(mtf_map_structured.get("ok") is True,
                  f"write_mtf_map failed: {mtf_map!r}")
            check(mtf_map_structured.get("indexByteSize") == 1 and
                  mtf_map_structured.get("siblingSupertiles", {}).get(
                      "count") == 2,
                  f"unexpected map metadata: {mtf_map!r}")

            mtf_palette_read = call_tool(process, "get_mtf_palette",
                                         {"path": "gfx.SC4Pal"}, 44)
            mtf_palette_read_structured = \
                mtf_palette_read["result"]["structuredContent"]
            check(mtf_palette_read_structured.get("ok") is True and
                  len(mtf_palette_read_structured.get("colors", [])) == 16,
                  f"get_mtf_palette failed: {mtf_palette_read!r}")

            mtf_palette_edit = call_tool(process, "edit_mtf_palette", {
                "path": "gfx.SC4Pal",
                "expectedRevision": mtf_palette_revision,
                "operation": {
                    "kind": "setColor",
                    "index": 3,
                    "color": {"r": 7, "g": 0, "b": 5},
                },
            }, 45)
            mtf_palette_edit_structured = \
                mtf_palette_edit["result"]["structuredContent"]
            check(mtf_palette_edit_structured.get("ok") is True,
                  f"edit_mtf_palette failed: {mtf_palette_edit!r}")
            mtf_palette_revision = \
                mtf_palette_edit_structured.get("revision", "")
            check(bool(mtf_palette_revision),
                  "edit_mtf_palette omitted revision")

            mtf_tileset_read = call_tool(process, "get_mtf_tileset", {
                "path": "gfx.SC4Tiles",
                "tile": 0,
            }, 46)
            mtf_tileset_read_structured = \
                mtf_tileset_read["result"]["structuredContent"]
            check(mtf_tileset_read_structured.get("ok") is True and
                  len(mtf_tileset_read_structured.get("tiles", [])) == 1 and
                  mtf_tileset_read_structured["tiles"][0]["rows"][0].get(
                      "bits") == "10100000",
                  f"get_mtf_tileset failed: {mtf_tileset_read!r}")

            mtf_super_read = call_tool(process, "get_mtf_supertiles", {
                "path": "gfx.SC4Super",
                "offset": 0,
                "pageSize": 1,
            }, 47)
            mtf_super_read_structured = \
                mtf_super_read["result"]["structuredContent"]
            check(mtf_super_read_structured.get("ok") is True and
                  mtf_super_read_structured.get("hasNext") is True and
                  mtf_super_read_structured.get("nextOffset") == 1,
                  f"get_mtf_supertiles failed: {mtf_super_read!r}")

            mtf_map_read = call_tool(process, "get_mtf_map", {
                "path": "gfx.SC4Map",
                "x": 0,
                "y": 0,
                "width": 2,
                "height": 1,
            }, 48)
            mtf_map_read_structured = \
                mtf_map_read["result"]["structuredContent"]
            check(mtf_map_read_structured.get("ok") is True and
                  mtf_map_read_structured.get("rows") == [[0, 1]],
                  f"get_mtf_map failed: {mtf_map_read!r}")

            (workspace / "mtf_program.bas").write_text(
                'FILE "gfx.SC4Pal"\n'
                'FILE "gfx.SC4Tiles"\n'
                'FILE "gfx.SC4Map"\n'
                "10 SCREEN 2\n"
                "20 CMD MTF 0\n"
                "30 CMD MTF 1\n"
                "40 CMD MTF 2\n"
                "50 END\n",
                encoding="utf-8",
            )
            mtf_compile = call_tool(process, "compile_program", {
                "path": "mtf_program.bas",
                "symbols": "none",
            }, 49)
            mtf_compile_structured = \
                mtf_compile["result"]["structuredContent"]
            check(mtf_compile_structured.get("ok") is True,
                  f"compiling authored MTF program failed: {mtf_compile!r}")
            mtf_compilation_id = mtf_compile_structured.get(
                "compilationId", "")
            check(bool(mtf_compilation_id),
                  "MTF compile omitted compilationId")
            check((workspace / "mtf_program.rom").is_file(),
                  "MTF compile did not write a ROM")

            mtf_debug = call_tool(process, "get_compilation_debug", {
                "compilationId": mtf_compilation_id,
                "pageSize": 1,
            }, 50)
            mtf_debug_structured = \
                mtf_debug["result"]["structuredContent"]
            check(mtf_debug_structured.get("ok") is True,
                  f"get_compilation_debug for MTF failed: {mtf_debug!r}")
            mtf_resources = mtf_debug_structured.get("resources", [])
            check([entry.get("path") for entry in mtf_resources] ==
                  ["gfx.SC4Pal", "gfx.SC4Tiles", "gfx.SC4Map"],
                  f"unexpected MTF resource order: {mtf_debug!r}")
            check([entry.get("index") for entry in mtf_resources] ==
                  [0, 1, 2],
                  f"unexpected MTF resource indices: {mtf_debug!r}")
            check(all("SC4Super" not in entry.get("path", "")
                      for entry in mtf_resources),
                  f"sibling .SC4Super leaked into resources: {mtf_debug!r}")

            mtf_palette_after_compile = call_tool(
                process, "edit_mtf_palette", {
                    "path": "gfx.SC4Pal",
                    "expectedRevision": mtf_palette_revision,
                    "operation": {
                        "kind": "setColor",
                        "index": 4,
                        "color": {"r": 2, "g": 6, "b": 1},
                    },
                }, 51)
            check(mtf_palette_after_compile["result"]["structuredContent"]
                  .get("ok") is True,
                  f"post-compile MTF edit failed: "
                  f"{mtf_palette_after_compile!r}")

            mtf_stale_debug = call_tool(process, "get_compilation_debug", {
                "compilationId": mtf_compilation_id,
            }, 52)
            mtf_stale_structured = \
                mtf_stale_debug["result"]["structuredContent"]
            check(mtf_stale_structured.get("motivo") == "compilation_stale",
                  f"expected MTF compilation stale: {mtf_stale_debug!r}")

            reference_overview = call_tool(process, "get_compiler_reference",
                                           {}, 53)
            reference_overview_structured = \
                reference_overview["result"]["structuredContent"]
            check(reference_overview_structured.get("ok") is True,
                  f"get_compiler_reference overview failed: "
                  f"{reference_overview!r}")
            check(reference_overview_structured.get("section") == "overview",
                  f"unexpected reference overview section: "
                  f"{reference_overview!r}")
            available_sections = reference_overview_structured.get(
                "availableSections", [])
            check(len(available_sections) == 9,
                  f"unexpected reference sections: {reference_overview!r}")
            check(any(section.get("id") == "openmsxSetup" for section in
                      available_sections),
                  f"missing openmsxSetup reference section: "
                  f"{reference_overview!r}")

            reference_section = call_tool(
                process, "get_compiler_reference",
                {"section": "specialCommands"}, 54)
            reference_section_structured = \
                reference_section["result"]["structuredContent"]
            check(reference_section_structured.get("ok") is True,
                  f"get_compiler_reference section failed: "
                  f"{reference_section!r}")
            special_names = {entry.get("name") for entry in
                             reference_section_structured.get("entries", [])}
            check("MTF" in special_names and "RUNASM" in special_names,
                  f"reference specialCommands incomplete: "
                  f"{reference_section!r}")

            reference_alias = call_tool(process, "get_compiler_reference",
                                        {"name": "?"}, 55)
            reference_alias_structured = \
                reference_alias["result"]["structuredContent"]
            check(reference_alias_structured.get("ok") is True,
                  f"get_compiler_reference alias lookup failed: "
                  f"{reference_alias!r}")
            alias_entries = reference_alias_structured.get("entries", [])
            check(len(alias_entries) == 1 and
                  alias_entries[0].get("name") == "PRINT" and
                  alias_entries[0].get("syntax", "").find("PRINT") >= 0,
                  f"reference alias lookup mismatch: {reference_alias!r}")

            reference_miss = call_tool(process, "get_compiler_reference",
                                       {"name": "no_such_reference"}, 56)
            reference_miss_structured = \
                reference_miss["result"]["structuredContent"]
            check(reference_miss_structured.get("ok") is False and
                  reference_miss_structured.get("motivo") ==
                  "reference_not_found",
                  f"expected reference_not_found: {reference_miss!r}")

            reference_setup = call_tool(
                process, "get_compiler_reference",
                {"section": "openmsxSetup"}, 57)
            reference_setup_structured = \
                reference_setup["result"]["structuredContent"]
            setup_content = reference_setup_structured.get("content", "")
            check(reference_setup_structured.get("ok") is True and
                  "--mcp-config" in setup_content and
                  "server/discover" in setup_content,
                  f"openmsxSetup reference content invalid: "
                  f"{reference_setup!r}")

            check_no_network_sockets(process.pid)
            check(source.read_text(encoding="utf-8").startswith(
                      '15 PRINT "HELLO"\n'),
                  "set_line did not persist the edit")

            process.stdin.close()
            remaining = process.stdout.read()
            return_code = process.wait(timeout=15)
            check(return_code == 0,
                  f"MCP server exited with status {return_code}")
            for line_text in remaining.splitlines():
                if not line_text.strip():
                    continue
                parsed = json.loads(line_text)
                seen_lines.append(parsed)
                check(parsed.get("jsonrpc") == "2.0",
                      f"Non-JSON-RPC trailing stdout: {line_text!r}")
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()

    print("MCP integration passed")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(run())
    except CheckFailure as error:
        print(f"MCP integration FAILED: {error}", file=sys.stderr)
        sys.exit(1)
    except Exception as error:
        print(f"MCP integration ERROR: {error}", file=sys.stderr)
        sys.exit(1)
