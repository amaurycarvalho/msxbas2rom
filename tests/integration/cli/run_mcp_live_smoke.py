#!/usr/bin/env python3
"""Optional live openMSX smoke test for the MCP memory-debug tools."""

import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from run_mcp_integration import CheckFailure, APP, META, check, check_no_network_sockets


def skip_reason():
    flatpak = os.environ.get("OPENMSX_FLATPAK_APP")
    if flatpak:
        if not shutil.which("flatpak"):
            return "flatpak executable not found"
    else:
        executable = os.environ.get("OPENMSX_EXECUTABLE", "openmsx")
        if shutil.which(executable) is None and not os.path.isfile(executable):
            return f"openMSX executable not found: {executable}"
    if os.name != "nt":
        if not (os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")
                or os.environ.get("SDL_VIDEODRIVER")):
            return "no display available for openMSX"
    return None


def send_and_read(process, method, params, request_id, timeout=120):
    params = dict(params)
    params["_meta"] = META
    message = {
        "jsonrpc": "2.0",
        "id": request_id,
        "method": method,
        "params": params,
    }
    process.stdin.write(json.dumps(message) + "\n")
    process.stdin.flush()
    import select
    ready, _, _ = select.select([process.stdout], [], [], timeout)
    check(bool(ready), f"Timed out waiting for response id {request_id}")
    line = process.stdout.readline()
    check(bool(line), f"Unexpected EOF waiting for response id {request_id}")
    try:
        response = json.loads(line.rstrip("\r\n"))
    except json.JSONDecodeError as exc:
        raise CheckFailure(f"Non-JSON stdout line: {line!r}: {exc}")
    check(response.get("jsonrpc") == "2.0",
          f"Invalid JSON-RPC envelope: {response!r}")
    check(response.get("id") == request_id,
          f"Unexpected response id: {response.get('id')!r}")
    return response


def call(process, name, arguments, request_id, timeout=120):
    return send_and_read(process, "tools/call",
                         {"name": name, "arguments": arguments},
                         request_id, timeout)


def run():
    reason = skip_reason()
    if reason:
        print(f"MCP live openMSX smoke SKIPPED: {reason}")
        return 0
    if not os.path.isfile(APP) or not os.access(APP, os.X_OK):
        raise CheckFailure(f"release binary not found or not executable: {APP}")

    with tempfile.TemporaryDirectory(prefix="msxbas2rom_mcp_live_") as directory:
        workspace = Path(directory)
        (workspace / "program.bas").write_text(
            '10 PRINT "LIVE"\n20 END\n', encoding="utf-8")
        process = subprocess.Popen(
            [APP, "--mcp", "--workspace", str(workspace)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            bufsize=1,
        )
        try:
            discover = send_and_read(process, "server/discover", {}, 1)
            check("result" in discover, f"discover failed: {discover!r}")
            compiled = call(process, "compile_program",
                            {"path": "program.bas"}, 2)
            structured = compiled["result"]["structuredContent"]
            check(structured.get("ok") is True,
                  f"compile_program failed: {compiled!r}")
            capture = call(process, "capture_msx_memory", {
                "path": "program.rom",
                "delaySeconds": 2,
                "accelerate": True,
                "screenshot": True,
                "screenshotMode": "scaled",
            }, 3)
            captured = capture["result"]["structuredContent"]
            check(captured.get("ok") is True,
                  f"live capture failed: {capture!r}")
            program_start = captured.get("programStart", {})
            check(program_start.get("status") == "started",
                  f"live capture did not wait for program start: "
                  f"{capture!r}")
            start_time = program_start.get("emulatedTime")
            check(isinstance(start_time, (int, float)) and start_time > 0,
                  f"live capture missing programStart.emulatedTime: "
                  f"{capture!r}")
            check(captured.get("emulatedTime", 0) >= start_time + 1.5,
                  f"live capture delay was not measured from program start: "
                  f"{capture!r}")
            capture_id = captured["captureId"]
            ram = call(process, "read_msx_memory", {
                "captureId": capture_id,
                "region": "ram",
                "address": 0xC000,
                "length": 16,
            }, 4)
            ram_data = ram["result"]["structuredContent"]
            check(ram_data.get("ok") is True and
                  len(ram_data.get("hex", "")) == 32,
                  f"live RAM read failed: {ram!r}")
            screenshot = call(process, "get_msx_screenshot",
                              {"captureId": capture_id}, 5)
            screenshot_result = screenshot["result"]
            check(screenshot_result.get("isError") is not True,
                  f"live screenshot failed: {screenshot!r}")
            content = screenshot_result.get("content", [])
            check(len(content) == 2 and content[1].get("type") == "image",
                  f"live screenshot image missing: {screenshot!r}")
            timeout_capture = call(process, "capture_msx_memory", {
                "path": "program.rom",
                "delaySeconds": 0.5,
                "programStartAddress": 4660,
                "programStartTimeoutSeconds": 1,
                "accelerate": True,
                "screenshot": False,
            }, 6)
            timeout_result = timeout_capture["result"]
            timeout_structured = timeout_result["structuredContent"]
            check(timeout_result.get("isError") is not True,
                  f"program start timeout must be recoverable: "
                  f"{timeout_capture!r}")
            check(timeout_structured.get("ok") is False and
                  timeout_structured.get("motivo") == "program_start_timeout",
                  f"live timeout did not report program_start_timeout: "
                  f"{timeout_capture!r}")
            timeout_detail = timeout_structured.get("detalhe", "")
            check("emulatedTime=" in timeout_detail and "pc=0x" in
                  timeout_detail and "0x1234" in timeout_detail,
                  f"live timeout diagnostic missing context: "
                  f"{timeout_capture!r}")
            check("programStartTimeoutSeconds" in timeout_structured.get(
                "dica", ""),
                  f"live timeout hint missing guidance: {timeout_capture!r}")
            check_no_network_sockets(process.pid)
            process.stdin.close()
            code = process.wait(timeout=30)
            check(code == 0, f"MCP server exited with status {code}")
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
    print("MCP live openMSX smoke passed")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(run())
    except CheckFailure as error:
        print(f"MCP live openMSX smoke FAILED: {error}", file=sys.stderr)
        sys.exit(1)
    except Exception as error:
        print(f"MCP live openMSX smoke ERROR: {error}", file=sys.stderr)
        sys.exit(1)
