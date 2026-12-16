// SPDX-License-Identifier: LGPL-2.1-or-later
// Build compatibility only (force-included on MSVC).
//
// Qt 6.5's headers call stdext::make_checked_array_iterator, which recent MSVC
// standard libraries removed. We build against Qt 6.5 on purpose (oldest supported
// runtime), so provide the trivial replacement: a checked iterator over a plain
// pointer is the pointer itself.
#pragma once
#if defined(_MSC_VER)
#include <cstddef>
#include <iterator>
#if !defined(_SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)
#define _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING
#endif
namespace stdext {
template <class T>
inline T* make_checked_array_iterator(T* ptr, std::size_t, std::size_t = 0) { return ptr; }
template <class T>
inline T* make_unchecked_array_iterator(T* ptr) { return ptr; }
} // namespace stdext
#endif
