#!/usr/bin/env bash
# Thin CLI bridge to the Unreal MCP server (Epic ModelContextProtocol plugin).
# Usage:
#   mcp.sh toolsets                          # list toolsets
#   mcp.sh describe <toolset>                # tool names + descriptions
#   mcp.sh call <toolset> <tool> ['<json>']  # call a toolset tool
# Session is cached and re-initialized automatically when stale.

URL="http://127.0.0.1:8000/mcp"
SESSION_FILE="${TMPDIR:-/tmp}/ue_mcp_session"

_hdr=(-H "Content-Type: application/json" -H "Accept: application/json, text/event-stream")

_init() {
	local s
	s=$(curl -s -m 8 -D - -o /dev/null -X POST "$URL" "${_hdr[@]}" \
		-d '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-03-26","capabilities":{},"clientInfo":{"name":"claude-code-bridge","version":"1.0"}}}' \
		| grep -i "Mcp-Session-Id" | tr -d '\r' | awk '{print $2}')
	[ -z "$s" ] && { echo "ERROR: MCP server not reachable at $URL" >&2; exit 1; }
	echo "$s" > "$SESSION_FILE"
	curl -s -m 8 -X POST "$URL" "${_hdr[@]}" -H "Mcp-Session-Id: $s" \
		-d '{"jsonrpc":"2.0","method":"notifications/initialized"}' > /dev/null
}

_post() {
	local body="$1" sess resp
	[ -f "$SESSION_FILE" ] || _init
	sess=$(cat "$SESSION_FILE")
	resp=$(curl -s -m 120 -X POST "$URL" "${_hdr[@]}" -H "Mcp-Session-Id: $sess" -d "$body")
	if [ -z "$resp" ] || echo "$resp" | grep -q '"code":-32'; then
		# stale session or transient error: re-init once and retry
		_init
		sess=$(cat "$SESSION_FILE")
		resp=$(curl -s -m 120 -X POST "$URL" "${_hdr[@]}" -H "Mcp-Session-Id: $sess" -d "$body")
	fi
	# strip SSE framing, print text content (or raw JSON on parse failure)
	echo "$resp" | sed -n 's/^data: //p' | python -c '
import sys, json
raw = sys.stdin.read().strip()
if not raw:
    sys.exit("EMPTY RESPONSE")
d = json.loads(raw)
if "error" in d:
    print("RPC ERROR:", json.dumps(d["error"], indent=1)); sys.exit(1)
r = d.get("result", {})
if r.get("isError"):
    print("TOOL ERROR:")
for c in r.get("content", []):
    print(c.get("text", json.dumps(c)))
'
}

case "$1" in
	toolsets)
		_post '{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"list_toolsets","arguments":{}}}'
		;;
	describe)
		_post "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":\"describe_toolset\",\"arguments\":{\"toolset_name\":\"$2\"}}}"
		;;
	call)
		ARGS="${4:-{\}}"
		_post "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":\"call_tool\",\"arguments\":{\"toolset_name\":\"$2\",\"tool_name\":\"$3\",\"arguments\":$ARGS}}}"
		;;
	*)
		echo "usage: mcp.sh toolsets | describe <toolset> | call <toolset> <tool> ['<json>']" >&2
		exit 1
		;;
esac
