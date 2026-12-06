// Claude Code PreToolUse guard for Bash (project-local, narrow scope).
// Blocks only the patterns codified in .claude/hookify.*.local.md:
// staging secrets/build artifacts, parallel PlatformIO envs, and
// interactive/unsafe shell forms. Exit 2 = block (stderr is shown to
// Claude); any parse problem fails open (exit 0) so tooling never wedges.
import { readFileSync } from "node:fs";

let input = "";
try {
  input = readFileSync(0, "utf8");
} catch {
  process.exit(0);
}

let command = "";
try {
  command = JSON.parse(input)?.tool_input?.command ?? "";
} catch {
  process.exit(0);
}
if (typeof command !== "string" || command === "") process.exit(0);

const RULES = [
  [
    /git\s+add\b.*(secrets\.h|public_key\.h|\.pio\b|\.stl\b|\.ino\.cpp\b)/s,
    "staging secrets/build artifacts is blocked (secrets.h, public_key.h, .pio/, *.stl, *.ino.cpp are git-ignored; never force-add them)",
  ],
  [
    /pio\s+run.*(?<!&)&(?!&)\s*pio\s+run|xargs\s+-[a-zA-Z]*P.*pio\s+run|parallel\s+.*pio\s+run/s,
    "parallel PlatformIO envs are blocked: run envs sequentially, one per command (build dir race on WSL mount)",
  ],
  [
    /StrictHostKeyChecking=no|sudo\s+-[a-zA-Z]*S(\s|$)|git\s+add\s+-p\b|git\s+rebase\s+-i\b/,
    "interactive/unsafe shell form is blocked: use StrictHostKeyChecking=accept-new, sudo -n, git add <file>, non-interactive rebase",
  ],
];

for (const [pattern, message] of RULES) {
  if (pattern.test(command)) {
    console.error(`Blocked by floodalert guard: ${message}.`);
    process.exit(2);
  }
}
process.exit(0);
