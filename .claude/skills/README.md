# Vendored skills

These skills are copied from
[mattpocock/skills](https://github.com/mattpocock/skills) at commit
`bbadaa631c37af594e5a05c9cefacd9956136b18` (plugin version 1.3.2). The
license is MIT. The full text is in [LICENSE](LICENSE).

## What is included

All 27 skills from the upstream Claude Code plugin manifest
(`.claude-plugin/plugin.json`): the `engineering` and `productivity` buckets.
Each folder is a byte-for-byte copy of its upstream folder. The only removed
files are the `agents/openai.yaml` files, because only Codex reads them.

## What is not included

- `skills/in-progress/`: beta skills. Upstream excludes them from the plugin.
- `skills/misc/migrate-to-shoehorn`: TypeScript only.
- `skills/misc/setup-pre-commit`: Husky, lint-staged and Prettier for npm
  projects. This repository uses `.githooks/` and `rake check`.
- `skills/misc/git-guardrails-claude-code`: it installs a PreToolUse hook that
  blocks git commands. `.claude/hooks/git_guard.rb` already does this.
- `skills/misc/scaffold-exercises`: course scaffolding for the `ai-hero-cli`
  tool.

## Update

1. Clone the upstream repository at the new commit.
2. Copy each folder from `skills/engineering/` and `skills/productivity/` to
   this folder. Do not copy `agents/`.
3. Update the commit in this file.
