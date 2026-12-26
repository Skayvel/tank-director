// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Preserve the 8+24 bit SourceMod ABI, skip INVALID_SERIAL for index 255.
inline unsigned TR251_NextSerial(unsigned index, unsigned &counter) {
    unsigned generation=counter++ & 0xffffffu;
    if(index==255 && generation==0xffffffu) generation=counter++ & 0xffffffu;
    return generation;
}
