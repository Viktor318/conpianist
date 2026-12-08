/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *
 *  Copyright (C) 2026 Viktor Oszkó <oszko.viktor@gmail.com>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// The code of the TinySoundFont library and, for the compressed samples of the .sf3
// files, of the stb_vorbis decoder (Library/TinySoundFont): both are compiled here, in a
// file of their own without the headers of JUCE (their short type names would clash).
// The library is used by SoundFontSynth.

#if defined(_MSC_VER)
 #pragma warning (push, 0)
#elif defined(__clang__)
 #pragma clang diagnostic push
 #pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wall"
 #pragma GCC diagnostic ignored "-Wextra"
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wunused-function"
#endif

#define STB_VORBIS_NO_STDIO // (the files are read by JUCE: their names may have any letters)
#define STB_VORBIS_HEADER_ONLY
#include "../../Library/TinySoundFont/stb_vorbis.c"
#define TSF_IMPLEMENTATION
#define TSF_NO_STDIO
#include "../../Library/TinySoundFont/tsf.h"
#undef STB_VORBIS_HEADER_ONLY
#include "../../Library/TinySoundFont/stb_vorbis.c"

#if defined(_MSC_VER)
 #pragma warning (pop)
#elif defined(__clang__)
 #pragma clang diagnostic pop
#elif defined(__GNUC__)
 #pragma GCC diagnostic pop
#endif
