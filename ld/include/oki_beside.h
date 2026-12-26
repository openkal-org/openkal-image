// oki_beside.h -- WHAT A CONFINED PROGRAM IS GIVEN BESIDE THE DIRECTORY OF AN IMAGE (0.10.2).
//
// The loader looks for what an image needs in the image's directory, then in `lib/<arch>/' and `lib/' there
// (docs/images.md). What a package manager installed has its run-time behind a link at one of these, so that one release
// of it serves every package. The link leads out of the image's directory, and so nowhere in a program that has no more
// than that directory: whoever starts one gives it the directory the link leads to as well, at the link's name.
//
// THE IMAGE'S DIRECTORY SAYS WHERE ITS LINKS LEAD, and a plugin that is not trusted brings its directory along. What is
// given for a link is therefore a directory of images and of nothing else: a link to a person's files gives nothing.
//
// C++ for those who start a program over openkal: the runner (openkal-run) and the plugins' host (openkal-plugin).
#pragma once

#include <oki.h>
#include <openkal/fs.h>
#include <openkal/types.h>
#include <openkal/version.h>

namespace oki_beside {

inline constexpr const char* places[] = { "lib/" OKI_ARCH, "lib" };

inline kal_uintptr length_of(const char* text) {
    kal_uintptr n = 0;
    while (text[n]) ++n;
    return n;
}

// Whether the file is an image, by the mark `okld note' writes into its first bytes.
inline bool is_image(kal_dir dir, const char* name, kal_uintptr length) {
    kal_file file{};
    if (kal_fs_open(dir, name, length, KAL_OPEN_READ, &file) != kal_ok) return false;
    char head[16] = {};
    const bool whole = kal_fs_read_at(file, head, sizeof head, 0) == static_cast<kal_intptr>(sizeof head);
    kal_close(kal_handle{ KAL_KIND_FILE, file.h });
    constexpr char wanted[] = "\x7f" "ELF.....OPENKAL";
    for (int i = 0; i < 16; ++i)
        if (wanted[i] != '.' && head[i] != wanted[i]) return false;
    return whole;
}

// Whether the directory holds images, and nothing else.
inline bool images_alone(kal_dir dir) {
    kal_uintptr at = 0;
    if (kal_fs_list_begin(dir, &at) != kal_ok) return false;
    for (bool found = false;; found = true) {
        char name[1024];
        kal_uintptr length = 0;
        int kind = 0;
        if (kal_fs_list_next(dir, &at, name, sizeof name, &length, &kind) != kal_ok) return false;
        if (at == 0) return found;
        if (kind != kal_node_file || length > sizeof name || !is_image(dir, name, length)) return false;
    }
}

// Whether `there', which `below' names beneath `above', is reached by a link. An implementation that does not say where
// a name leads is taken to have followed one.
inline bool by_a_link(kal_dir above, const char* below, kal_dir there) {
    char outer[4096], inner[4096];
    const kal_intptr outer_length = kal_fs_resolved_name(above, ".", 1, outer, sizeof outer);
    const kal_intptr inner_length = kal_fs_resolved_name(there, ".", 1, inner, sizeof inner);
    if (outer_length <= 0 || inner_length <= 0) return true;
    kal_uintptr n = static_cast<kal_uintptr>(outer_length);
    const kal_uintptr m = static_cast<kal_uintptr>(inner_length), rest = length_of(below);
    if (n > sizeof outer || m > sizeof inner) return true;
    const auto separates = [](char c) { return c == '/' || c == '\\'; };
    while (n > 0 && separates(outer[n - 1])) --n;
    if (m != n + 1 + rest) return true;
    const auto same = [&](char a, char b) { return a == b || (separates(a) && separates(b)); };
    for (kal_uintptr i = 0; i < n; ++i)
        if (!same(outer[i], inner[i])) return true;
    if (!separates(inner[n])) return true;
    for (kal_uintptr i = 0; i < rest; ++i)
        if (!same(below[i], inner[n + 1 + i])) return true;
    return false;
}

// Whether `there', the place `below' beside an image in `above', is given to a program that has `above'.
inline bool given(kal_dir above, const char* below, kal_dir there) {
    return by_a_link(above, below, there) && images_alone(there);
}

}  // namespace oki_beside
