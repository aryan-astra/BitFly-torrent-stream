#include "ThemeChime.h"

#ifdef Q_OS_WIN
#include <QEvent>
#include <QThread>
#include <QThreadPool>
#include <atomic>
#include <mutex>
#include <qt_windows.h>
#include <xaudio2.h>
#endif

namespace bitfly {
#ifdef Q_OS_WIN
namespace {
// All device management stays on the worker. XAudio2 supplies the real-time
// thread that requests samples directly from our preloaded mixer.
class Stream final : public IXAudio2VoiceCallback, public IXAudio2EngineCallback {
  public:
    Stream(HANDLE wake, std::mutex& mutex, sound::Queue& queue)
        : wake(wake), mutex(mutex), queue(queue) {}
    ~Stream() {
        close();
    }

    using Create = HRESULT(WINAPI*)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR);
    bool open(Create create) {
        if (FAILED(create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR)))
            return false;
        if (FAILED(engine->RegisterForCallbacks(this)))
            return false;
        registered = true;
        // A null device ID follows the Windows default, including headset changes.
        if (FAILED(engine->CreateMasteringVoice(&master, XAUDIO2_DEFAULT_CHANNELS,
                                                XAUDIO2_DEFAULT_SAMPLERATE, 0, nullptr, nullptr,
                                                AudioCategory_SoundEffects)))
            return false;
        WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, sound::rate, sound::rate * 4, 4, 16, 0};
        return SUCCEEDED(
            engine->CreateSourceVoice(&voice, &format, XAUDIO2_VOICE_NOPITCH, 1.f, this));
    }
    void close() {
        if (engine) {
            engine->StopEngine();
            if (registered)
                engine->UnregisterForCallbacks(this);
            if (voice)
                voice->DestroyVoice();
            if (master)
                master->DestroyVoice();
            engine->Release();
        }
        engine = nullptr;
        voice = nullptr;
        master = nullptr;
        registered = false;
        failed = false;
        mixer = {};
    }
    bool ready() const {
        return voice && !failed;
    }
    bool start() {
        return SUCCEEDED(voice->Start(0));
    }
    void pause() {
        voice->Stop(0);
    }

  private:
    HANDLE wake;
    std::mutex& mutex;
    sound::Queue& queue;
    IXAudio2* engine = nullptr;
    IXAudio2MasteringVoice* master = nullptr;
    IXAudio2SourceVoice* voice = nullptr;
    bool registered = false;
    std::atomic_bool failed{false};
    sound::Mixer mixer;
    std::array<sound::Samples, 4> buffers{};
    size_t next = 0;

    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32 bytesRequired) noexcept override {
        // No file IO, allocation or blocking on the engine thread. A concurrent
        // UI submission can defer a new attack by one block, never its decay.
        if (!bytesRequired)
            return;
        XAUDIO2_VOICE_STATE state{};
        voice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        for (size_t count = state.BuffersQueued; count < buffers.size(); ++count) {
            sound::Requests requests{};
            {
                std::unique_lock lock(mutex, std::try_to_lock);
                if (lock)
                    requests = queue.take();
            }
            auto& pcm = buffers[next];
            mixer.render(requests, pcm);
            XAUDIO2_BUFFER packet{};
            packet.AudioBytes = sizeof(pcm);
            packet.pAudioData = reinterpret_cast<const BYTE*>(pcm.data());
            const auto result = voice->SubmitSourceBuffer(&packet);
            if (FAILED(result)) {
                OnCriticalError(result);
                return;
            }
            next = (next + 1) % buffers.size();
            if (bytesRequired <= packet.AudioBytes)
                return;
            bytesRequired -= packet.AudioBytes;
        }
    }
    void STDMETHODCALLTYPE OnCriticalError(HRESULT) noexcept override {
        failed = true;
        SetEvent(wake);
    }
    void STDMETHODCALLTYPE OnVoiceError(void*, HRESULT error) noexcept override {
        OnCriticalError(error);
    }
    void STDMETHODCALLTYPE OnProcessingPassStart() noexcept override {}
    void STDMETHODCALLTYPE OnProcessingPassEnd() noexcept override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() noexcept override {}
    void STDMETHODCALLTYPE OnBufferStart(void*) noexcept override {}
    void STDMETHODCALLTYPE OnBufferEnd(void*) noexcept override {}
    void STDMETHODCALLTYPE OnLoopEnd(void*) noexcept override {}
    void STDMETHODCALLTYPE OnStreamEnd() noexcept override {}
};
} // namespace

struct ThemeChime::Output {
    enum State { Idle, Prepare, Active };
    QThreadPool worker;
    HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::atomic_bool stopping{false};
    std::atomic<State> state{Prepare};
    std::mutex mutex;
    sound::Queue queue;

    Output() {
        if (wake)
            worker.start([this] { run(); });
    }
    ~Output() {
        if (wake) {
            stopping = true;
            SetEvent(wake);
            worker.waitForDone();
            CloseHandle(wake);
        }
    }
    void run() {
        sound::preload();
        const auto com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        // The Qt MinGW SDK only ships the 2.8 import library. Use Windows'
        // built-in 2.9 implementation without distributing another runtime.
        const auto dll = LoadLibraryExW(L"XAudio2_9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const auto create =
            dll ? reinterpret_cast<Stream::Create>(GetProcAddress(dll, "XAudio2Create")) : nullptr;
        if (create)
            listen(create);
        else
            qWarning("Windows XAudio2 is unavailable for BitFly interface sounds");
        if (dll)
            FreeLibrary(dll);
        if (SUCCEEDED(com))
            CoUninitialize();
    }
    void listen(Stream::Create create) {
        Stream stream(wake, mutex, queue);
        bool playing = false;
        SetEvent(wake);
        while (!stopping) {
            // Stop mixing after the longest cue drains, but avoid restarting
            // the device between actions. Release an unused endpoint entirely.
            const DWORD idle = stream.ready() ? 12000 : INFINITE;
            const auto event = WaitForSingleObject(wake, playing ? 1200 : idle);
            if (stopping || event == WAIT_FAILED)
                break;
            if (event == WAIT_TIMEOUT) {
                if (playing)
                    stream.pause();
                else {
                    state = Idle;
                    stream.close();
                }
                playing = false;
                continue;
            }
            const bool prepare = state.exchange(Active) == Prepare;
            if (playing && stream.ready())
                continue;
            if (!stream.ready()) {
                stream.close();
                playing = false;
            }
            {
                std::lock_guard lock(mutex);
                if (queue.empty() && !prepare)
                    continue;
            }
            for (int attempt = 0; attempt < 2; ++attempt) {
                if (stream.ready() || stream.open(create)) {
                    {
                        std::lock_guard lock(mutex);
                        if (queue.empty())
                            break;
                    }
                    if (stream.start()) {
                        playing = true;
                        break;
                    }
                }
                stream.close();
                if (attempt == 0)
                    QThread::msleep(60);
            }
            if (!stream.ready()) {
                std::lock_guard lock(mutex);
                queue = {};
                qWarning("Unable to start BitFly interface sounds");
            }
        }
    }
};
#else
struct ThemeChime::Output {};
#endif

ThemeChime::ThemeChime() : output(std::make_unique<Output>()) {}
ThemeChime::~ThemeChime() = default;

bool ThemeChime::eventFilter(QObject* watched, QEvent* event) {
#ifdef Q_OS_WIN
    // Waking a sleeping Bluetooth endpoint can take longer than a whole
    // gesture. Prepare on the first movement back in the window, silently.
    if (output->state == Output::Idle &&
        (event->type() == QEvent::WindowActivate || event->type() == QEvent::Enter ||
         event->type() == QEvent::MouseMove)) {
        output->state = Output::Prepare;
        SetEvent(output->wake);
    }
#endif
    return QObject::eventFilter(watched, event);
}

void ThemeChime::submit(sound::Trigger trigger) {
#ifdef Q_OS_WIN
    std::lock_guard lock(output->mutex);
    if (output->wake && output->queue.push(trigger))
        SetEvent(output->wake);
#else
    Q_UNUSED(trigger)
#endif
}
} // namespace bitfly
