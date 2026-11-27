#!/usr/bin/env ruby

require "json"
require "digest"
require "open3"
require "fileutils"
require_relative "../../tools/hooks/repository"

input = JSON.parse($stdin.read.then { it.strip.empty? ? "{}" : it })
exit 0 if input["stop_hook_active"]

root = Repository.root
exit 0 unless root
Dir.chdir(root)

files = Repository.dirty_files.select { Repository.code_file?(it) }.sort
exit 0 if files.empty?

fingerprint = Digest::SHA256.hexdigest(files.map { "#{it}\0#{File.file?(it) ? Digest::SHA256.file(it) : "-"}" }.join("\n"))
stamp = File.join(root, "build", ".verified")
exit 0 if File.file?(stamp) && File.read(stamp) == fingerprint

out, status = Open3.capture2e("rake", "check")
if status.success?
  FileUtils.mkdir_p(File.dirname(stamp))
  File.write(stamp, fingerprint)
  exit 0
end

warn out.lines.last(60).join
warn "`rake check` failed on the changed code. Fix it before you stop."
exit 2
