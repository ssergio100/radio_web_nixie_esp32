#include "aac_decoder.h"
#include "../AudioDiagnostics.h"
#include <Arduino.h>

AACDecoder::AACDecoder(Audio& audioRef) : Decoder(audioRef) {}

bool AACDecoder::open(const uint8_t* asc, uint32_t size) {
    if (m_handle) faad_decoder_close(&m_handle);
    m_info = {};
    m_info.struct_size = sizeof(m_info);
    m_raw = asc != nullptr;
    faad_config config{};
    faad_status status = faad_config_init(&config, sizeof(config));
    if (status == FAAD_OK) {
        config.stream_format = m_raw ? FAAD_STREAM_RAW : FAAD_STREAM_ADTS;
        config.output_format = FAAD_OUTPUT_16BIT;
        status = faad_decoder_open(&config, asc, size, &m_handle);
    }
    if (status == FAAD_OK) return true;
    Audio::AUDIO_LOG_ERROR("FAAD3: {}", faad_strerror(status));
    return false;
}

bool AACDecoder::init() {
    reset();
    m_out16.alloc_array(pcmCapacity, "AAC PCM16");
    if (!m_out16.valid()) return false;
    return open(nullptr, 0);
}

void AACDecoder::clear() {
    if (m_handle && faad_decoder_flush(m_handle) != FAAD_OK) reset();
    m_validSamples = 0;
}

void AACDecoder::reset() {
    if (m_handle) faad_decoder_close(&m_handle);
    m_out16.reset();
    m_validSamples = 0;
    m_frameBytes = 0;
    m_sbr = 0;
    m_isPS = false;
    m_raw = false;
    m_info = {};
}

bool AACDecoder::isValid() { return m_handle != nullptr; }

int32_t AACDecoder::findSyncWord(uint8_t* buf, int32_t nBytes) {
    const int MIN_ADTS_HEADER_SIZE = 7;
    if (buf == nullptr || nBytes < MIN_ADTS_HEADER_SIZE) { return -1; }

    auto validate = [MIN_ADTS_HEADER_SIZE](const uint8_t* buf, int32_t bytesAvailable) -> bool { // check the ADTS header for validity
        if (bytesAvailable < MIN_ADTS_HEADER_SIZE) { return false; }

        // Layer (bits 14-15) must be 00
        if ((buf[1] & 0x06) != 0x00) { return false; }

        // Sampling Frequency Index (Bits 18-21) cannot be invalid
        uint8_t sampling_frequency_index = (buf[2] & 0x3C) >> 2;
        if (sampling_frequency_index > 12) { return false; }

        // Frame length (bits 30-42) must be at least the header size
        int frame_length = ((buf[3] & 0x03) << 11) | (buf[4] << 3) | ((buf[5] & 0xE0) >> 5);
        if (frame_length < MIN_ADTS_HEADER_SIZE) { return false; }

        return true;
    };

    /* find byte-aligned syncword (12 bits = 0xFFF) */
    for (int32_t i = 0; i <= nBytes - MIN_ADTS_HEADER_SIZE; i++) {
        if ((buf[i + 0] & SYNCWORDH) == SYNCWORDH && (buf[i + 1] & SYNCWORDL) == SYNCWORDL) {
            int32_t bytesAvailable = nBytes - i;
            if (!validate(&buf[i], bytesAvailable)) { continue; }

            int frame_length = ((buf[i + 3] & 0x03) << 11) | (buf[i + 4] << 3) | ((buf[i + 5] & 0xE0) >> 5);
            if (i + frame_length + 1 >= nBytes) {
                return -1; // Puffergrenze überschritten, kein gültiger Header
            }
            /* find a second byte-aligned syncword (12 bits = 0xFFF) */
            if ((buf[i + frame_length + 0] & SYNCWORDH) == SYNCWORDH && (buf[i + frame_length + 1] & SYNCWORDL) == SYNCWORDL) { return i; }
        }
    }

    return -1;
}

uint8_t AACDecoder::getChannels() { return m_info.channels; }
uint32_t AACDecoder::getSampleRate() { return m_info.sample_rate; }
uint32_t AACDecoder::getOutputSamples() { return m_validSamples; }
uint8_t AACDecoder::getBitsPerSample() { return 16; }
uint32_t AACDecoder::getBitRate() {
    if (!m_validSamples || !m_info.channels) return 0;
    return uint64_t(m_frameBytes) * 8 * m_info.sample_rate / (m_validSamples / m_info.channels);
}
uint32_t AACDecoder::getAudioDataStart() { return 0; }
uint32_t AACDecoder::getAudioFileDuration() { return 0; }
const char* AACDecoder::getStreamTitle() { return nullptr; }
const char* AACDecoder::whoIsIt() { return "AAC"; }

int32_t AACDecoder::decode(uint8_t* inbuf, int32_t* bytesLeft, int32_t* outbuf) {
    m_validSamples = 0;
    if (!m_handle || !m_out16.valid()) return -100;
    if (!inbuf || !bytesLeft || !outbuf || *bytesLeft <= 0) return AAC_ERR;
    if (!m_raw && *bytesLeft >= 10 && memcmp(inbuf, "ID3", 3) == 0) return AAC_ID3_HDR;

    const int available = *bytesLeft;
    const bool primeiroBloco = !m_info.channels;
    uint32_t consumed = 0, written = 0, flags = 0;
    const uint32_t startUs = micros();
    faad_status status = faad_decode_frame(m_handle, inbuf, available, &consumed,
                                           m_out16.get(), pcmCapacity * sizeof(int16_t), &written, &flags);
    const uint32_t decodedAtUs = micros();
    audio_diag::marcar(audio_diag::Gerenciamento);
    if (status == FAAD_ERR_NEED_MORE_DATA) return AAC_MORE_DATA;
    if (consumed > uint32_t(available) || written > pcmCapacity * sizeof(int16_t)) return -100;
    *bytesLeft -= consumed;

    if (status == FAAD_OK && written) {
        if ((flags & FAAD_FRAME_FORMAT_CHANGED) || !m_info.channels)
            status = faad_decoder_get_info(m_handle, &m_info);
        if (status == FAAD_OK && (!m_info.sample_rate || !m_info.channels || m_info.channels > 2 ||
            written % (sizeof(int16_t) * m_info.channels) || written > 2048 * m_info.channels * sizeof(int16_t)))
            status = FAAD_ERR_OUTPUT_TOO_SMALL;
        if (status == FAAD_OK) {
            m_validSamples = written / sizeof(int16_t);
            m_sbr = (flags & FAAD_FRAME_SBR) ? (m_info.frame_samples > 1024 ? 1 : 2) : 0;
            m_isPS = (flags & FAAD_FRAME_PS) != 0;
            m_frameBytes = consumed;
        }
    }
    if (!m_raw) {
        audio_diag::decoded(inbuf, available, consumed, -int(status), m_info.sample_rate, m_info.channels,
                            primeiroBloco ? m_info.sample_rate : audio.getSampleRate(),
                            primeiroBloco ? m_info.channels : audio.getChannels(),
                            m_sbr, m_isPS, m_out16.get(), m_validSamples,
                            decodedAtUs - startUs, decodedAtUs);
    }
    if (status == FAAD_ERR_NO_MEMORY || status == FAAD_ERR_OUTPUT_TOO_SMALL ||
        status == FAAD_ERR_INVALID_ARGUMENT || status == FAAD_ERR_UNSUPPORTED) {
        Audio::AUDIO_LOG_ERROR("FAAD3: {}", faad_strerror(status));
        return -100;
    }
    if (status != FAAD_OK) return AAC_ERR;
    if (!m_validSamples) return AAC_NONE;

    // O caminho de ganho, VU e I2S espera sempre pares estéreo PCM32.
    audio_diag::marcar(audio_diag::Conversao);
    if (m_info.channels == 1) {
        for (unsigned i = 0; i < m_validSamples; ++i)
            outbuf[2 * i] = outbuf[2 * i + 1] = int32_t(m_out16[i]) * 65536;
    } else {
        for (unsigned i = 0; i < m_validSamples; ++i) outbuf[i] = int32_t(m_out16[i]) * 65536;
    }
    return AAC_NONE;
}

void AACDecoder::setRawBlockParams(uint8_t channels, uint32_t sampleRate, uint8_t, uint32_t profile, uint32_t) {
    // O contêiner M4A fornece os parâmetros do AudioSpecificConfig fora do fluxo.
    static constexpr uint32_t rates[] = {96000, 88200, 64000, 48000, 44100, 32000, 24000,
                                        22050, 16000, 12000, 11025, 8000, 7350};
    uint8_t index = 0;
    while (index < sizeof(rates) / sizeof(*rates) && rates[index] != sampleRate) ++index;
    if (index == sizeof(rates) / sizeof(*rates) || !channels || channels > 2 || profile != FAAD_OBJ_LC) {
        Audio::AUDIO_LOG_ERROR("FAAD3: unsupported M4A configuration");
        reset();
        return;
    }
    const uint8_t asc[] = {uint8_t((profile << 3) | (index >> 1)), uint8_t((index << 7) | (channels << 3))};
    if (!open(asc, sizeof(asc))) reset();
}

std::vector<uint32_t> AACDecoder::getMetadataBlockPicture() { return {}; }
const char* AACDecoder::arg1() { return m_raw ? "AAC HeaderFormat: RAW" : "AAC HeaderFormat: ADTS"; }
const char* AACDecoder::arg2() {
    if (m_sbr == 1) return "upsampled SBR";
    if (m_sbr == 2) return "downsampled SBR";
    return "without SBR";
}
int32_t AACDecoder::val1() { return m_isPS; }
int32_t AACDecoder::val2() { return m_sbr; }
