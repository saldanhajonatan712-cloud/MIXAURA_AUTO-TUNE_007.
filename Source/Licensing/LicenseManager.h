#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <functional>
#include <memory>

/**
    MIX AURA license client. Completely separate from the audio engine:
    - network calls run on a background thread (never on the audio thread);
    - the audio thread only reads one std::atomic<bool> (isLicensed());
    - the local authorization is an RSA-3072 signed token from the server, bound to this device,
      stored encrypted per-device; any manual edit breaks the signature and is rejected.
*/
class LicenseManager : private juce::Thread
{
public:
    enum class State { NotConfigured, Inactive, Active, NeedsOnlineCheck, Expired, Revoked };

    LicenseManager();
    ~LicenseManager() override;

    /** Lock-free, audio-thread safe. */
    bool isLicensed() const noexcept { return licensed.load (std::memory_order_relaxed); }

    State getState() const;
    juce::String getEmail() const;
    juce::String getStatusText() const;
    juce::String getLastMessage() const;
    bool isBusy() const noexcept { return busy.load(); }

    void activate (const juce::String& email, const juce::String& key);
    void deactivate();
    void revalidateNow();

    /** Called on the message thread whenever state/message changes. */
    std::function<void()> onChange;

    static juce::String getDeviceId();
    static juce::String getDeviceName();

    // exposed for the offline unit test
    static bool verifySignature (const juce::String& payload, const juce::String& sigHex, const juce::String& modulusHex, const juce::String& expHex);

private:
    void run() override;
    void loadLocal();
    void saveLocal();
    void clearLocal();
    bool acceptToken (const juce::String& payload, const juce::String& sigHex);
    void recompute();
    juce::var post (const juce::String& endpoint, juce::DynamicObject* body, bool& networkOk);
    void notify();
    juce::File storageFile() const;

    mutable juce::CriticalSection lock;
    juce::String email, key, payload, signature, message;
    juce::int64 chk = 0, exp = 0;
    bool revoked = false;
    std::atomic<bool> licensed { false }, busy { false };

    enum class Job { None, Activate, Deactivate, Validate };
    Job pending = Job::None;
    juce::String pendingEmail, pendingKey;
    juce::WaitableEvent wake;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LicenseManager)
};
