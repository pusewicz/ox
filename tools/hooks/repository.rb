require "open3"

module Repository
  C_PATTERN = %r{\A(?:include|src|test)/.+\.[ch]\z}
  BUILD_PATTERN = %r{\A(?:(?:.+/)?CMakeLists\.txt|cmake/.+|test/fixtures/.+|tools/.+\.rb|CMakePresets\.json|Rakefile|\.clang-format|\.clang-tidy)\z}
  MARKER = "TODO-UPDATE-COMMENT"
  MARKER_EXEMPT = %r{\A(?:tools/hooks/|\.githooks/|.+\.md\z)}

  module_function

  def root
    out, status = Open3.capture2("git", "rev-parse", "--show-toplevel", err: File::NULL)
    status.success? ? out.strip : nil
  end

  def git(*args)
    out, status = Open3.capture2("git", *args)
    raise "git #{args.join(" ")} failed" unless status.success?

    out
  end

  def c_file?(path) = C_PATTERN.match?(path)

  def code_file?(path) = c_file?(path) || BUILD_PATTERN.match?(path)

  def staged_files = git("diff", "--cached", "--name-only", "--diff-filter=ACMR", "-z").split("\0")

  def dirty_files
    git("status", "--porcelain", "--untracked-files=all", "-z").split("\0").filter_map do |entry|
      next unless entry.length > 3 && entry[2] == " "

      entry[3..]
    end
  end

  def unstaged_files
    tracked = git("diff", "--name-only", "-z").split("\0")
    untracked = git("ls-files", "--others", "--exclude-standard", "-z").split("\0")
    tracked + untracked
  end

  def staged_marker_lines
    path = nil
    number = 0
    git("diff", "--cached", "-U0", "--no-color", "--diff-filter=ACMR").each_line.with_object([]) do |line, hits|
      if line.start_with?("+++ ")
        path = line.chomp.delete_prefix("+++ b/")
      elsif (match = line.match(/\A@@ -\S+ \+(\d+)/))
        number = Integer(match[1])
      elsif line.start_with?("+")
        hits << "#{path}:#{number}: #{line[1..].strip}" if line.scrub.include?(MARKER) && !MARKER_EXEMPT.match?(path)
        number += 1
      end
    end
  end

  def staged_unformatted_files
    staged_files.select { c_file?(it) }.reject do |path|
      blob = git("show", ":#{path}")
      _, status = Open3.capture2e("clang-format", "--dry-run", "-Werror", "--assume-filename=#{path}", stdin_data: blob)
      status.success?
    end
  end
end
