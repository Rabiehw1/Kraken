// SPDX-License-Identifier: MIT
#pragma once
#include "session.h"
#include "Emu/Audio/AudioBackend.h"

// cellAudio performs channel conversion for the stereo layout requested here.
class PrivateAudio final : public AudioBackend {
    std::atomic<bool> stop{true};
    std::thread consumer;
public:
    ~PrivateAudio() override { Close(); }
    std::string_view GetName() const override { return "Helios"; }
    bool Open(std::string_view, AudioFreq freq, AudioSampleSize size, AudioChannelCnt, audio_channel_layout) override {
        Close();
        if (freq != AudioFreq::FREQ_48K) return false;
        m_sample_size=size;
        m_sampling_rate=freq;
        m_channels=2;
        m_layout=audio_channel_layout::stereo;
        stop=false;
        consumer=std::thread([this] {
            using namespace std::chrono;
            auto next=steady_clock::now();
            while (!stop) {
                {
                    std::lock_guard lock(m_cb_mutex);
                    if (m_playing && m_write_callback) {
                        s16 pcm[960]{};
                        if (m_sample_size == AudioSampleSize::FLOAT) {
                            f32 samples[960]{};
                            m_write_callback(sizeof(samples),samples);
                            convert_to_s16(960,samples,pcm);
                        } else {
                            m_write_callback(sizeof(pcm),pcm);
                        }
                        tv5::sound().send(pcm,480);
                    }
                }
                next+=milliseconds(10);
                if (steady_clock::now()-next>milliseconds(40)) next=steady_clock::now();
                std::this_thread::sleep_until(next);
            }
        });
        return true;
    }
    void Close() override {
        stop=true;
        if (consumer.joinable()) consumer.join();
        m_playing=false;
    }
    f64 GetCallbackFrameLen() override { return 0.01; }
    void Play() override { std::lock_guard lock(m_cb_mutex); m_playing=true; }
    void Pause() override { std::lock_guard lock(m_cb_mutex); m_playing=false; }
    bool IsPlaying() override { std::lock_guard lock(m_cb_mutex); return m_playing; }
};
