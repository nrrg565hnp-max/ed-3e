#pragma once

namespace devilution {

/**
 * @brief ed-3e: 1 builds the test binary, 0 the released one.
 *
 * This is deliberately a macro and not just a constant: the test helpers (the cheat hotkeys in
 * ed3e/test_build.cpp) must not be compiled into the released binary at all, and only the
 * preprocessor can remove them. `Ed3eTestBuild` mirrors it for the code that has to stay.
 *
 * Building a test binary:
 *  - set this to 1, rebuild, copy the result to ed-3e-test.exe, set it back to 0, rebuild,
 *  - while it is 1 the saves and settings live in a separate folder (`devxmods/ed3e_test`), so a
 *    test never touches the real save.
 *
 * Never ship a build with this enabled.
 */
#define ED3E_TEST_BUILD 1

constexpr bool Ed3eTestBuild = ED3E_TEST_BUILD != 0;

} // namespace devilution
