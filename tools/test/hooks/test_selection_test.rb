require "minitest/autorun"
require_relative "../../hooks/test_selection"

class TestSelectionTest < Minitest::Test
  EXISTING = %w[test_helper types version].freeze

  def suites(*paths, existing: EXISTING) = TestSelection.suites(paths, existing)

  def test_public_header_maps_to_its_suite
    assert_equal %w[types], suites("include/ox/types.h")
  end

  def test_main_header_and_source_map_to_the_ox_suite
    assert_equal %w[ox], suites("include/ox.h", "src/ox.c", existing: EXISTING + %w[ox])
  end

  def test_source_maps_to_its_suite
    assert_equal %w[types], suites("src/types.c")
  end

  def test_test_file_maps_to_its_suite
    assert_equal %w[version], suites("test/ox/version_test.c")
  end

  def test_version_template_maps_to_the_version_suite
    assert_equal %w[version], suites("cmake/version.h.in")
  end

  def test_suites_are_unique_and_sorted
    assert_equal %w[types version], suites("test/ox/version_test.c", "include/ox/types.h", "src/types.c")
  end

  def test_files_that_are_not_code_select_no_tests
    assert_equal [], suites("docs/DESIGN.md", "GLOSSARY.md")
  end

  def test_suite_that_does_not_exist_selects_all_tests
    assert_nil suites("src/ox.c")
    assert_nil suites("include/ox/math.h")
  end

  def test_test_helper_selects_all_tests
    assert_nil suites("test/test_helper.c")
    assert_nil suites("test/test_helper.h")
    assert_nil suites("cmake/test_helper_discover.cmake")
  end

  def test_fixture_selects_all_tests
    assert_nil suites("test/fixtures/test_helper/first_test.c")
    assert_nil suites("test/fixtures/test_helper/expected/list.txt")
    assert_nil suites("test/fixtures/lint_fail/int.c")
  end

  def test_other_code_or_build_file_selects_all_tests
    assert_nil suites("Rakefile")
    assert_nil suites("test/CMakeLists.txt")
    assert_nil suites("src/private.h")
    assert_nil suites("include/ox/types.h", "Rakefile")
  end
end
