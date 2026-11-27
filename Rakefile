require "open3"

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

desc "Run clang-tidy over C sources, and check that each lint_fail file fails"
task lint: "build:debug" do
  sh(*CLANG_TIDY, *Dir.glob("{src,test}/**/*.c").grep_v(%r{\Atest/(?:compile_fail|lint_fail)/}))
  Dir.glob(LINT_FAIL_GLOB).each do |path|
    out, status = Open3.capture2e(*CLANG_TIDY, path)
    diagnostics = out.lines.grep(/: (?:error|warning): /)
    next if !status.success? && diagnostics.one? && diagnostics.first.include?("[custom-scalar-types,")

    abort "#{path}: clang-tidy must report exactly one custom-scalar-types error. It reported:\n#{out}"
  end
end

desc "Format check, lint, tests and sanitized tests"
task check: %w[format:check lint test sanitize]
