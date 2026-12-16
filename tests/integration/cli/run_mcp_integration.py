#!/usr/bin/env python3
"""End-to-end MCP stdio integration test for msxbas2rom."""

import json
import os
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


def run():
    if not os.path.isfile(APP) or not os.access(APP, os.X_OK):
        raise CheckFailure(f"release binary not found or not executable: {APP}")

    with tempfile.TemporaryDirectory(
            prefix="msxbas2rom_mcp_integration_") as directory:
        workspace = Path(directory)
        source = workspace / "program.bas"
        source.write_text('10 PRINT "HI"\n20 END\n', encoding="utf-8")
        (workspace / "notes.txt").write_text("alpha\nbeta\n",
                                             encoding="utf-8")

        process = subprocess.Popen(
            [APP, "--mcp", "--workspace", str(workspace)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            bufsize=1,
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
            tool_names = {tool["name"] for tool in tools["result"]["tools"]}
            for expected in ("compile_program", "get_symbols", "get_line",
                             "set_line", "search_source"):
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
