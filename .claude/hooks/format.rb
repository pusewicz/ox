#!/usr/bin/env ruby

require "json"
require_relative "../../tools/hooks/repository"

input = JSON.parse($stdin.read.then { it.strip.empty? ? "{}" : it })
path = input.dig("tool_input", "file_path")
exit 0 unless path

root = Repository.root
exit 0 unless root

absolute = File.expand_path(path, input["cwd"] || Dir.pwd)
exit 0 unless absolute.start_with?("#{root}/") && File.file?(absolute)
exit 0 unless Repository.c_file?(absolute.delete_prefix("#{root}/"))
exit 0 if File.read(absolute).match?(/^(?:<{7}|>{7})(?: |$)/)

exit(system("clang-format", "-i", absolute) ? 0 : 1)
