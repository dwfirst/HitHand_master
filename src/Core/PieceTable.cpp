#include "../core/AudioDocument.h"
#include <algorithm>
#include <stdexcept>

namespace hit_hand {

void PieceTable::addSegment(uint64_t offset, size_t length, float gain, bool muted) {
    Segment seg;
    seg.offset = offset;
    seg.length = length;
    seg.gain = gain;
    seg.muted = muted;
    segments_.push_back(seg);
}

size_t PieceTable::totalLength() const {
    size_t total = 0;
    for (const auto& seg : segments_) {
        if (!seg.muted) {
            total += seg.length;
        }
    }
    return total;
}

uint64_t PieceTable::sourceOffsetAt(size_t sample) const {
    uint64_t currentPos = 0;
    
    for (const auto& seg : segments_) {
        if (!seg.muted) {
            if (currentPos + seg.length > sample) {
                return seg.offset + (sample - currentPos);
            }
            currentPos += seg.length;
        }
    }
    
    return 0; // Beyond table
}

size_t PieceTable::segmentLengthAt(size_t sample) const {
    uint64_t currentPos = 0;
    
    for (const auto& seg : segments_) {
        if (!seg.muted) {
            if (currentPos + seg.length > sample) {
                return seg.length;
            }
            currentPos += seg.length;
        }
    }
    
    return 0; // Beyond table
}

} // namespace hit_hand
