#ifndef ASCII_FOLD_HPP
#define ASCII_FOLD_HPP

#include <cstddef>

namespace Transit
{

/// Copy UTF-8 @p src to @p dst as ASCII, because the watch's glance fonts have
/// ASCII glyphs only: accented Latin letters lose their accents ("Hôtel" ->
/// "Hotel"), ligatures and sharp s are spelled out, common punctuation gets its
/// ASCII form and anything else becomes '?'. Writes at most dstSize - 1
/// characters, never part of a folded character, and always NUL-terminates.
/// Returns the length written.
size_t foldToAscii(const char* src, size_t srcLen, char* dst, size_t dstSize);

} // namespace Transit

#endif // ASCII_FOLD_HPP
