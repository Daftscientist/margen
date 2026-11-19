#!/usr/bin/env bash
# Render a Claude Code session JSONL into readable Markdown (user text, assistant text, one-line tool calls).
# Thinking blocks and tool results are omitted; the raw .jsonl next to the output is the faithful copy.
# Usage: scripts/render-transcript.sh <session.jsonl> <out.md>
set -euo pipefail
IN="${1:?usage: render-transcript.sh <session.jsonl> <out.md>}"
OUT="${2:?usage: render-transcript.sh <session.jsonl> <out.md>}"

{
  echo "# Planning transcript"
  echo
  echo "Rendered from \`$(basename "$IN")\` on $(date -u +%Y-%m-%dT%H:%M:%SZ). Visible user and assistant text only; tool calls appear as one-line summaries. The raw JSONL is the complete record."
} > "$OUT"

jq -r '
def clean: gsub("(?s)<system-reminder>.*?</system-reminder>"; "") | gsub("^\\s+|\\s+$"; "");
def toolline: (.name + ": " + ((.input.description // .input.command // .input.prompt // .input.file_path // (.input | keys | join(","))) | tostring | split("\n")[0] | .[0:160]));
select((.type=="user" or .type=="assistant") and (.isSidechain | not) and (.isMeta | not)) |
(.timestamp // "") as $ts |
if .type=="user" then
  (.message.content) as $c |
  ( if ($c|type)=="string" then ($c | clean)
    else ([$c[]? | select(.type=="text") | .text | clean] | join("\n\n")) end ) as $t |
  if ($t|length) > 0 then "\n## User  (" + $ts + ")\n\n" + $t + "\n" else empty end
else
  [ .message.content[]? |
      if .type=="text" then (.text | clean)
      elif .type=="tool_use" then "> tool: " + toolline
      else empty end ] as $parts |
  if ($parts|length) > 0 then "\n## Assistant  (" + $ts + ")\n\n" + ($parts | join("\n\n")) + "\n" else empty end
end' "$IN" >> "$OUT"

echo "wrote $OUT ($(wc -l < "$OUT") lines)"
