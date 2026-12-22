#pragma once
#include <stdint.h>
#include <string.h>

// Desquish::Fill (02D4E504). Decode whole tokens between the original
// resumable reads. Leave partial headers, split literals and exceptional
// cases at their first byte for the guest state machine.
static inline unsigned sonic_stream_tokens(const uint8_t* src, unsigned available,
        uint8_t* out, unsigned capacity, unsigned history, unsigned* produced) {
    unsigned in = 0, done = 0;
    while (available-in >= 8 && done < capacity && done < 32768) {
        unsigned pos = in;
        unsigned first = src[pos++], len = first & 63, next = first;
        while ((next & 128) && pos-in < 4) {
            next = src[pos++];
            len = (len << 7) | (next & 127);
        }
        if (next & 128) break;
        uint8_t* dst = out + done;
        if (first & 64) {
            len += 3;
            if (len > capacity-done) break;
            unsigned dist = 0;
            do {
                next = src[pos++];
                dist = (dist << 7) | (next & 127);
            } while ((next & 128) && pos-in < 8 && dist < (1u<<24));
            if ((next & 128) || !dist || dist > history + done) break;
            // Overlapping runs repeat the bytes already produced. Grow the
            // available prefix on each copy so memcpy never overlaps.
            if (dist == 1) memset(dst, dst[-1], len);
            else {
                unsigned copied = 0;
                while (copied < len) {
                    unsigned chunk = len-copied < dist ? len-copied : dist;
                    memcpy(dst + copied, dst + copied - dist, chunk);
                    copied += chunk;
                    dist += chunk;
                }
            }
        } else {
            if (!len || len > capacity-done || len > available-pos) break;
            memcpy(dst, src+pos, len);
            pos += len;
        }
        done += len;
        in = pos;
    }
    *produced = done;
    return in;
}
