#include "AudioDiagnostics.h"
#include <Arduino.h>
#include <esp_err.h>

namespace audio_diag {
std::atomic<bool> detalharCpu{false};
std::atomic<unsigned> etapaCpu{Gerenciamento};
namespace {
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Snapshot counters{};
uint32_t lastWriteUs = 0;
uint32_t lastDecodeUs = 0;
bool awaitingFirstWrite = false;
int previous[2]{}, previousStep[2]{};
bool connectedBlocks = false;
bool detailed = false;
}

void setDetailed(bool enabled) {
    portENTER_CRITICAL(&lock);
    detailed = enabled;
    connectedBlocks = false;
    portEXIT_CRITICAL(&lock);
}

void reset() {
    portENTER_CRITICAL(&lock);
    const uint32_t session = counters.session + 1;
    counters = {};
    counters.session = session;
    connectedBlocks = false;
    lastWriteUs = 0;
    awaitingFirstWrite = false;
    portEXIT_CRITICAL(&lock);
}

void skipped(size_t bytes) {
    portENTER_CRITICAL(&lock);
    counters.skippedBytes += bytes;
    connectedBlocks = false;
    portEXIT_CRITICAL(&lock);
}

Snapshot snapshot() {
    portENTER_CRITICAL(&lock);
    const Snapshot value = counters;
    portEXIT_CRITICAL(&lock);
    return value;
}

void decoded(const uint8_t* input, int available, uint32_t consumed, uint32_t error,
             uint32_t rate, uint32_t channels, uint32_t configuredRate, uint32_t configuredChannels,
             uint32_t sbr, bool ps, const int16_t* pcm, uint32_t samples, uint32_t elapsedUs, uint32_t decodedAtUs) {
    const bool sync = available >= 7 && input[0] == 0xff && (input[1] & 0xf6) == 0xf0;
    const int length = sync ? ((input[3] & 3) << 11) | (input[4] << 3) | (input[5] >> 5) : 0;
    const bool valid = sync && ((input[2] >> 2) & 15) < 13 &&
                       length >= ((input[1] & 1) ? 7 : 9) && length <= available;
    const uint32_t now = millis();
    portENTER_CRITICAL(&lock);
    auto& d = counters;
    ++d.frames;
    d.decodeUs += elapsedUs;
    lastDecodeUs = decodedAtUs;
    awaitingFirstWrite = !error && samples > 0;
    if (elapsedUs > d.decodeMaxUs) d.decodeMaxUs = elapsedUs;
    if (!valid) ++d.invalidHeaders;
    else {
        ++d.adts;
        if (consumed != uint32_t(length)) ++d.lengthMismatch;
    }
    if (error) {
        ++d.decodeErrors;
        d.lastError = error;
        connectedBlocks = false;
    } else if (samples && samples <= 4096 && (channels == 1 || channels == 2) &&
               samples >= 2 * channels && samples % channels == 0) {
        if (channels != d.channels || rate != d.sampleRate) connectedBlocks = false;
        d.sampleRate = rate;
        d.channels = channels;
        d.sbr = sbr;
        d.ps = ps;
        if (rate != configuredRate || channels != configuredChannels) ++d.formatMismatch;
        ++d.pcmBlocks;
        if (!detailed) {
            portEXIT_CRITICAL(&lock);
            return;
        }
        bool jump = false;
        if (connectedBlocks) ++d.boundaries;
        for (unsigned ch = 0; ch < channels; ++ch) {
            if (connectedBlocks) {
                const int delta = abs(int(pcm[ch]) - previous[ch]);
                const int next = abs(int(pcm[ch + channels]) - pcm[ch]);
                if (uint32_t(delta) > d.maxDelta) d.maxDelta = delta;
                // Indício de degrau isolado, não uma prova de estalo.
                if (delta >= 4096 && delta > 4 * next && delta > 4 * previousStep[ch]) jump = true;
            }
            const unsigned end = samples - channels + ch;
            previous[ch] = pcm[end];
            previousStep[ch] = abs(int(pcm[end]) - pcm[end - channels]);
        }
        if (jump) {
            ++d.jumps;
            d.lastJumpMs = now;
        }
        connectedBlocks = true;
    } else {
        connectedBlocks = false;
    }
    portEXIT_CRITICAL(&lock);
}

void written(size_t requested, size_t accepted, int result, uint32_t rate, uint32_t dmaFrames,
             uint32_t writeStartUs) {
    const uint32_t now = micros();
    const uint32_t nowMs = millis();
    portENTER_CRITICAL(&lock);
    auto& d = counters;
    d.outputRate = rate;
    d.dmaFrames = dmaFrames;
    ++d.writes;
    d.writeUs += uint32_t(now - writeStartUs);
    // Uma escrita parcial pode gerar várias chamadas para o mesmo bloco PCM.
    if (awaitingFirstWrite) {
        d.processingUs += uint32_t(writeStartUs - lastDecodeUs);
        ++d.processedBlocks;
        awaitingFirstWrite = false;
    }
    if (result == ESP_ERR_TIMEOUT) ++d.timeouts;
    else if (result != ESP_OK) ++d.errors;
    if (!accepted) ++d.zero;
    else {
        if (accepted < requested) ++d.partial;
        if (accepted % 8) ++d.unaligned;
        if (lastWriteUs && rate) {
            const uint32_t gap = now - lastWriteUs;
            if (gap > d.maxGapUs) d.maxGapUs = gap;
            // As escritas são observadas no retorno do driver, não nos pinos.
            if (uint64_t(gap) * rate > uint64_t(dmaFrames) * 1000000) {
                ++d.longGaps;
                d.lastGapMs = nowMs;
            }
        }
        lastWriteUs = now;
    }
    portEXIT_CRITICAL(&lock);
}
}
