#pragma once

#include <stdint.h>
#include <stddef.h>
#include <atomic>

namespace audio_diag {
enum Etapa : unsigned { Decodificacao, Conversao, Medidor, Volume, SaidaI2S, Gerenciamento, TotalEtapas };
extern std::atomic<bool> detalharCpu;
extern std::atomic<unsigned> etapaCpu;
inline void marcar(Etapa etapa) {
    etapaCpu.store(etapa, std::memory_order_relaxed);
}

struct Snapshot {
    uint32_t session, skippedBytes, frames, adts, invalidHeaders, lengthMismatch, decodeErrors, lastError;
    uint32_t sampleRate, channels, sbr, ps, formatMismatch, decodeMaxUs;
    uint32_t pcmBlocks, boundaries, jumps, maxDelta, lastJumpMs;
    uint32_t outputRate, dmaFrames, writes, partial, zero, timeouts, errors, unaligned;
    uint32_t maxGapUs, longGaps, lastGapMs;
    uint64_t decodeUs, processingUs, writeUs;
    uint32_t processedBlocks;
};

void setDetailed(bool enabled);
void reset();
void skipped(size_t bytes);
Snapshot snapshot();
void decoded(const uint8_t* input, int available, uint32_t consumed, uint32_t error,
             uint32_t rate, uint32_t channels, uint32_t configuredRate, uint32_t configuredChannels,
             uint32_t sbr, bool ps, const int16_t* pcm, uint32_t samples, uint32_t elapsedUs, uint32_t decodedAtUs);
void written(size_t requested, size_t accepted, int result, uint32_t rate, uint32_t dmaFrames,
             uint32_t writeStartUs);
}
