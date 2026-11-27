#!/usr/bin/env ruby

require "json"
require "shellwords"

OPTIONS_WITH_VALUE = %w[-C -c --git-dir --work-tree --namespace --exec-path].freeze
SEGMENT_SEPARATOR = /&&|\|\||[;|\n&]/

def words(segment)
  Shellwords.split(segment)
rescue ArgumentError
  segment.split
end

def git_invocation(segment)
  tokens = words(segment).drop_while { it.match?(/\A\w+=/) }
  return nil unless tokens.first == "git"

  tokens.shift
  until tokens.empty? || !tokens.first.start_with?("-")
    option = tokens.shift
    tokens.shift if OPTIONS_WITH_VALUE.include?(option)
  end
  subcommand = tokens.shift
  subcommand && [subcommand, tokens]
end

def short_flag?(args, letter) = args.any? { it.match?(/\A-[a-zA-Z]*#{letter}[a-zA-Z]*\z/) }

def verdict(subcommand, args)
  return ["deny", "--no-verify skips the git hooks"] if args.include?("--no-verify")

  case subcommand
  when "reset"
    ["deny", "git reset --hard discards work"] if args.include?("--hard")
  when "clean"
    ["deny", "git clean -f deletes untracked files"] if args.include?("--force") || short_flag?(args, "f")
  when "branch"
    ["deny", "git branch -D deletes unmerged branches"] if args.include?("-D")
  when "checkout", "restore"
    ["deny", "this discards every unstaged change"] if args.include?(".")
  when "push"
    if args.any? { it.start_with?("--force", "+") } || short_flag?(args, "f")
      ["deny", "force pushes rewrite shared history"]
    else
      ["ask", "push only when the user said so"]
    end
  when "commit"
    if short_flag?(args, "n")
      ["deny", "-n skips the git hooks"]
    else
      ["ask", "commit only when the user said so"]
    end
  end
end

input = JSON.parse($stdin.read.then { it.strip.empty? ? "{}" : it })
command = input.dig("tool_input", "command").to_s

decisions = command.split(SEGMENT_SEPARATOR).filter_map { git_invocation(it) }.filter_map { verdict(*it) }
decision = decisions.find { it.first == "deny" } || decisions.first
exit 0 unless decision

puts JSON.generate(hookSpecificOutput: {hookEventName: "PreToolUse", permissionDecision: decision[0], permissionDecisionReason: decision[1]})
