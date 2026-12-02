#include <core/re.h>
#include <tinytest.h>

spec("PCRE2 SDK integration") {
  it("matches explicit byte ranges and reuses the compiled pattern") {
    re_t compiled = NULL;
    re_match_result_t match;
    const char input[] = {'x', 0, 'A', '\n', 'B'};
    check_equal(re_compile_n("A.B", 3, NULL, &compiled), RE_STATUS_OK);
    check_not_null(compiled);
    check_equal(re_matchn(compiled, input, sizeof(input), NULL, &match), RE_STATUS_OK);
    check_equal(match.index, 2u);
    check_equal(match.length, 3u);
    check_equal(re_matchn(compiled, input, 4, NULL, &match), RE_STATUS_NO_MATCH);
    check_equal(re_matchn(compiled, input, REGEX_TEXT_BYTES + 1u, NULL, &match), RE_STATUS_TEXT_LIMIT);
    re_destroy(compiled);
  }
  it("checks the compile budget and invalid patterns before publication") {
    re_t compiled = NULL;
    check_equal(re_compile_n("x", REGEX_PATTERN_BYTES + 1u, NULL, &compiled), RE_STATUS_PATTERN_LIMIT);
    check_null(compiled);
    check_equal(re_validate_n("(", 1, NULL), RE_STATUS_INVALID_PATTERN);
  }
}
