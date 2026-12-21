# Netplay's build check (src/main/main.cpp passes it on): everyone in a session
# needs a build that runs the game the same way. The ID is a hash of what the
# committed files hold, not of which commit they're in, so a PC build and the
# Android build (its own branch, android/) made from the same release get the
# same ID:
#   the recompiled code's inputs (the TOML configs, symbols, patches/),
#   src/ and include/ (but not src/android/, the phone's own controls and
#     launcher), and
#   the runtime (lib/N64ModernRuntime's commit and lib-patches/N64ModernRuntime/:
#     the deterministic mode and the stick conversion).
# Not the renderer, the menus' library and their patches (rt64, plume,
# RecompFrontend), the build files or the docs: those don't change what the
# game computes. lib-patches/N64Recomp/ (Android only) makes the phone's
# float-to-int conversions give what a PC's give.
#
# Keep a change to these files the same on both branches (Android-only code
# behind __ANDROID__), or phones and PCs can't play together.
#
# Sets BTGA_BUILD_ID: 12 hex digits, or "unknown" without Git.
function(btga_netplay_build_id)
    set(BTGA_BUILD_ID "unknown" PARENT_SCOPE)
    find_package(Git QUIET)
    if (NOT GIT_FOUND)
        return()
    endif()
    set(git "${GIT_EXECUTABLE}" -c safe.directory=*)
    execute_process(
        COMMAND ${git} ls-tree -r --full-tree HEAD -- src include lib/N64ModernRuntime lib-patches/N64ModernRuntime
            patches patches.toml battletanxga.us.rev0.toml n_aspMain.us.rev0.toml BattleTanxGASyms
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        RESULT_VARIABLE result OUTPUT_VARIABLE tree ERROR_QUIET)
    if (NOT result EQUAL 0 OR tree STREQUAL "")
        return()
    endif()
    # Each line: mode, type, object hash, a tab, the path. src/android/ left out.
    string(REGEX REPLACE "[^\n]*\tsrc/android/[^\n]*\n" "" tree "${tree}")
    string(SHA1 hash "${tree}")
    string(SUBSTRING "${hash}" 0 12 id)
    set(BTGA_BUILD_ID "${id}" PARENT_SCOPE)

    # Configured again after a commit, pull or checkout (Git appends to
    # logs/HEAD), so a build without a fresh configure, as Gradle's for the
    # APK, doesn't keep the last commit's ID.
    execute_process(
        COMMAND ${git} rev-parse --absolute-git-dir
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        RESULT_VARIABLE result OUTPUT_VARIABLE git_dir OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if (result EQUAL 0 AND EXISTS "${git_dir}/logs/HEAD")
        set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${git_dir}/logs/HEAD")
    endif()
endfunction()
