require_relative "repository"

module TestSelection
  SUITE_PATTERNS = [
    %r{\Ainclude/(ox)\.h\z},
    %r{\Ainclude/ox/(\w+)\.h\z},
    %r{\Asrc/(\w+)\.c\z},
    %r{\Atest/(?!fixtures/)(?:.+/)?(\w+)_test\.c\z},
    %r{\Acmake/(version)\.h\.in\z}
  ].freeze

  module_function

  def suite_for(path) = SUITE_PATTERNS.filter_map { it.match(path)&.[](1) }.first

  def suites(paths, existing)
    selected = paths.select { Repository.code_file?(it) }.map do |path|
      suite = suite_for(path)
      return nil unless existing.include?(suite)

      suite
    end
    selected.uniq.sort
  end
end
