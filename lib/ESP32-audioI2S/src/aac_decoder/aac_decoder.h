#pragma once

#include "../Audio.h"
#include "faad3/faad3.h"

class AACDecoder : public Decoder {

  public:
    enum : int8_t {
        AAC_ID3_HDR = 100,
        AAC_MORE_DATA = 101,
        AAC_NONE = 0,
        AAC_ERR = -1,
    };

    AACDecoder(Audio& audioRef);
    ~AACDecoder() { reset(); }
    bool                  init() override;
    void                  clear() override;
    void                  reset() override;
    bool                  isValid() override;
    int32_t               findSyncWord(uint8_t* buf, int32_t nBytes) override;
    uint8_t               getChannels() override;
    uint32_t              getSampleRate() override;
    uint32_t              getOutputSamples() override;
    uint8_t               getBitsPerSample() override;
    uint32_t              getBitRate() override;
    uint32_t              getAudioDataStart() override;
    uint32_t              getAudioFileDuration() override;
    const char*           getStreamTitle() override;
    const char*           whoIsIt() override;
    int32_t               decode(uint8_t* inbuf, int32_t* bytesLeft, int32_t* outbuf) override;
    void                  setRawBlockParams(uint8_t channels, uint32_t sampleRate, uint8_t BPS, uint32_t tsis, uint32_t AuDaLength) override;
    std::vector<uint32_t> getMetadataBlockPicture() override;
    const char*           arg1() override;
    const char*           arg2() override;
    virtual int32_t       val1() override; // Paramertric Stereo
    virtual int32_t       val2() override; // SBR

  private:
    static constexpr uint32_t pcmCapacity = 2048 * 2;
    ps_ptr<int16_t> m_out16;
    faad_decoder* m_handle = nullptr;
    faad_stream_info m_info{};
    uint32_t m_frameBytes = 0;
    uint16_t m_validSamples = 0;
    uint8_t m_sbr = 0;
    bool m_isPS = false;
    bool m_raw = false;
    static constexpr uint8_t SYNCWORDH = 0xff;
    static constexpr uint8_t SYNCWORDL = 0xf0;

    bool open(const uint8_t* asc, uint32_t size);
};
