require "open3"

$stdout.sync = true

ENV.delete("CPATH")
ENV.delete("C_INCLUDE_PATH")

C_GLOB = "{include,src,test}/**/*.{c,h}"
LINT_FAIL_GLOB = "test/lint_fail/*.c"
CLANG_TIDY = %w[clang-tidy --quiet --experimental-custom-checks -p build/debug].freeze

def c_files = Dir.glob(C_GLOB)

task default: :check

desc "Point git at .githooks"
task :setup do
  sh "git config core.hooksPath .githooks"
end

%w[debug sanitize release].each do |preset|
  namespace :build do
    desc "Configure and build the #{preset} preset"
    task preset do
      sh "cmake --preset #{preset}" unless File.exist?("build/#{preset}/build.ninja")
      sh "cmake --build --preset #{preset}"
    end
  end

  namespace :test do
    desc "Build and test the #{preset} preset"
    task preset => "build:#{preset}" do
      sh "ctest --preset #{preset}"
    end
  end
end

desc "Build the debug preset"
task build: "build:debug"

desc "Build and test the debug preset"
task test: "test:debug"

desc "Build and test under ASan and UBSan"
task sanitize: "test:sanitize"

desc "Format C sources in place"
task :format do
  sh "clang-format", "-i", *c_files
end

namespace :format do
  desc "Fail when C sources are not formatted"
  task :check do
    sh "clang-format", "--dry-run", "-Werror", *c_files
  end
end

namespace :lint do
  desc "Run clang-tidy over C sources"
  task sources: "build:debug" do
    sh(*CLANG_TIDY, *Dir.glob("{src,test}/**/*.c").grep_v(%r{\Atest/(?:compile_fail|lint_fail)/}))
  end

  desc "Check that each lint_fail file gives exactly one custom-scalar-types error"
  task fixtures: "build:debug" do
    failed = Dir.glob(LINT_FAIL_GLOB).sort.reject do |path|
      out, status = Open3.capture2e(*CLANG_TIDY, path)
      diagnostics = out.lines.grep(/: (?:error|warning): /)
      passed = !status.success? && diagnostics.one? && diagnostics.first.include?("[custom-scalar-types,")
      puts "#{passed ? "ok  " : "FAIL"} #{path}"
      unless passed
        puts "  #{diagnostics.size} diagnostics, expected 1 custom-scalar-types error."
        puts out unless out.empty?
      end
      passed
    end
    abort "#{failed.size} lint_fail files did not give exactly one custom-scalar-types error." unless failed.empty?
  end
end

desc "Run clang-tidy over C sources and the lint_fail files"
task lint: %w[lint:sources lint:fixtures]

desc "Format check, lint, tests and sanitized tests"
task check: %w[format:check lint test sanitize]
