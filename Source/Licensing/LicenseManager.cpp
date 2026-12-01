#include "LicenseManager.h"
#include "LicenseConfig.h"
#include <juce_cryptography/juce_cryptography.h>

using namespace juce;

namespace
{
int64 nowSec() { return (int64) (Time::currentTimeMillis() / 1000); }
String sha256Hex (const String& s) { return SHA256 (s.toRawUTF8(), s.getNumBytesAsUTF8()).toHexString().toLowerCase(); }
}

LicenseManager::LicenseManager() : Thread ("MixAuraLicense")
{
    loadLocal();
    startThread (Thread::Priority::low);
}

LicenseManager::~LicenseManager()
{
    alive->store (false);
    signalThreadShouldExit();
    wake.signal();
    stopThread (12000);
}

// ---------------------------------------------------------------- device identity
String LicenseManager::getDeviceId()
{
    // Hardware/OS identifiers combined (not only the MAC address), hashed so no raw id leaves the machine.
    auto ids = SystemStats::getMachineIdentifiers (SystemStats::MachineIdFlags::uniqueId
                                                   | SystemStats::MachineIdFlags::fileSystemId);
    String base = ids.joinIntoString ("|");
    if (base.isEmpty()) base = SystemStats::getComputerName() + "|" + SystemStats::getOperatingSystemName();
    return sha256Hex ("mixaura-device:" + base);
}

String LicenseManager::getDeviceName()
{
    return SystemStats::getComputerName() + " (" + SystemStats::getOperatingSystemName() + ")";
}

// ---------------------------------------------------------------- crypto
bool LicenseManager::verifySignature (const String& data, const String& sigHex, const String& modulusHex, const String& expHex)
{
    if (modulusHex.length() < 256 || sigHex.isEmpty()) return false;
    BigInteger n, e, s;
    n.parseString (modulusHex, 16);
    e.parseString (expHex, 16);
    s.parseString (sigHex, 16);
    if (s.compare (n) >= 0) return false;
    s.exponentModulo (e, n);

    const int k = (modulusHex.length() + 1) / 2;                    // modulus bytes
    const String digestInfo = "3031300d060960864801650304020105000420";
    const String hash = sha256Hex (data);
    const int padLen = k - 3 - digestInfo.length() / 2 - 32;
    if (padLen < 8) return false;
    String expected = "0001" + String::repeatedString ("ff", padLen) + "00" + digestInfo + hash;
    String got = s.toString (16).toLowerCase().paddedLeft ('0', k * 2);
    return got == expected;
}

// ---------------------------------------------------------------- local storage
File LicenseManager::storageFile() const
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
        .getChildFile (LicenseConfig::kProductFolder).getChildFile ("license.dat");
}

static void cipher (MemoryBlock& mb, bool encrypt)
{
    // Per-device key: a copied license.dat does not decrypt on another computer.
    const String seed = LicenseManager::getDeviceId() + ":mixaura-store";
    SHA256 h (seed.toRawUTF8(), seed.getNumBytesAsUTF8());
    auto raw = h.getRawData();
    BlowFish bf (raw.getData(), (int) raw.getSize());
    if (encrypt) bf.encrypt (mb); else bf.decrypt (mb);
}

void LicenseManager::loadLocal()
{
    auto f = storageFile();
    MemoryBlock mb;
    if (! f.existsAsFile() || ! f.loadFileAsData (mb) || mb.getSize() == 0) { recompute(); return; }
    cipher (mb, false);
    auto v = JSON::parse (mb.toString());
    if (auto* o = v.getDynamicObject())
    {
        const ScopedLock sl (lock);
        email = o->getProperty ("email").toString();
        key = o->getProperty ("key").toString();
        payload = o->getProperty ("payload").toString();
        signature = o->getProperty ("signature").toString();
    }
    if (! acceptToken (payload, signature)) { const ScopedLock sl (lock); payload.clear(); signature.clear(); }
    recompute();
}

void LicenseManager::saveLocal()
{
    auto* o = new DynamicObject();
    {
        const ScopedLock sl (lock);
        o->setProperty ("email", email); o->setProperty ("key", key);
        o->setProperty ("payload", payload); o->setProperty ("signature", signature);
    }
    const String json = JSON::toString (var (o), true);
    MemoryBlock mb (json.toRawUTF8(), json.getNumBytesAsUTF8());
    cipher (mb, true);
    auto f = storageFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithData (mb.getData(), mb.getSize());
}

void LicenseManager::clearLocal()
{
    { const ScopedLock sl (lock); payload.clear(); signature.clear(); chk = exp = 0; }
    storageFile().deleteFile();
}

/** Accepts a token only if the server signature, device binding and dates are all valid. */
bool LicenseManager::acceptToken (const String& p, const String& sig)
{
    if (! verifySignature (p, sig, LicenseConfig::kPublicModulusHex, LicenseConfig::kPublicExponentHex)) return false;
    auto v = JSON::parse (p);
    auto* o = v.getDynamicObject();
    if (o == nullptr || o->getProperty ("dev").toString() != getDeviceId()) return false;
    const int64 c = (int64) o->getProperty ("chk"), x = (int64) o->getProperty ("exp"), iat = (int64) o->getProperty ("iat");
    if (x <= nowSec() || iat > nowSec() + 86400) return false;   // expired, or clock wound back far
    const ScopedLock sl (lock);
    payload = p; signature = sig; chk = c; exp = x;
    email = o->getProperty ("email").toString();
    revoked = false;
    return true;
}

void LicenseManager::recompute()
{
    const ScopedLock sl (lock);
    licensed.store (payload.isNotEmpty() && exp > nowSec());
}

LicenseManager::State LicenseManager::getState() const
{
    const ScopedLock sl (lock);
    if (String (LicenseConfig::kPublicModulusHex).isEmpty()) return State::NotConfigured;
    if (revoked) return State::Revoked;
    if (payload.isEmpty()) return State::Inactive;
    if (exp <= nowSec()) return State::Expired;
    if (chk <= nowSec()) return State::NeedsOnlineCheck;
    return State::Active;
}

String LicenseManager::getEmail() const { const ScopedLock sl (lock); return email; }
String LicenseManager::getLastMessage() const { const ScopedLock sl (lock); return message; }

String LicenseManager::getStatusText() const
{
    switch (getState())
    {
        case State::NotConfigured:    return "Licenciamento nao configurado neste build";
        case State::Inactive:         return "Licenca INATIVA";
        case State::Revoked:          return "Licenca REVOGADA";
        case State::Expired:          return "Autorizacao offline expirou - conecte a internet";
        case State::NeedsOnlineCheck:
        {
            const ScopedLock sl (lock);
            const int days = (int) jmax ((int64) 0, (exp - nowSec()) / 86400);
            return "Licenca ATIVA - validacao online pendente (" + String (days) + " dias offline restantes)";
        }
        case State::Active:           return "Licenca ATIVA";
    }
    return {};
}

// ---------------------------------------------------------------- requests (GUI thread -> worker)
void LicenseManager::activate (const String& e, const String& k)
{
    { const ScopedLock sl (lock); pending = Job::Activate; pendingEmail = e.trim(); pendingKey = k.trim(); }
    wake.signal();
}
void LicenseManager::deactivate()     { { const ScopedLock sl (lock); pending = Job::Deactivate; } wake.signal(); }
void LicenseManager::revalidateNow()  { { const ScopedLock sl (lock); pending = Job::Validate; } wake.signal(); }

void LicenseManager::notify()
{
    recompute();
    std::weak_ptr<std::atomic<bool>> weak = alive;
    MessageManager::callAsync ([this, weak]
    {
        if (auto a = weak.lock()) if (a->load() && onChange) onChange();
    });
}

var LicenseManager::post (const String& endpoint, DynamicObject* body, bool& networkOk)
{
    networkOk = false;
    auto* wrapper = new DynamicObject();
    wrapper->setProperty ("inputs", var (body));
    wrapper->setProperty ("mode", "live");
    const URL url = URL (String (LicenseConfig::kServerBase) + endpoint).withPOSTData (JSON::toString (var (wrapper), true));
    if (! url.isWellFormed() || ! url.toString (false).startsWithIgnoreCase ("https://")) return {};   // HTTPS only

    int status = 0;
    auto stream = url.createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inPostData)
                                             .withExtraHeaders ("Content-Type: application/json")
                                             .withConnectionTimeoutMs (12000)
                                             .withStatusCode (&status));
    if (stream == nullptr) return {};
    const String text = stream->readEntireStreamAsString();
    if (status < 200 || status >= 500) return {};
    networkOk = true;
    auto v = JSON::parse (text);
    for (auto* k : { "output", "result", "data" })        // tolerate a wrapped response
        if (v.hasProperty (k) && v[k].hasProperty ("ok")) return v[k];
    return v;
}

// ---------------------------------------------------------------- worker thread
void LicenseManager::run()
{
    bool firstPass = true;
    while (! threadShouldExit())
    {
        Job job;
        String e, k;
        {
            const ScopedLock sl (lock);
            job = pending; pending = Job::None; e = pendingEmail; k = pendingKey;
            if (job == Job::None && payload.isNotEmpty() && key.isNotEmpty() && (firstPass || chk <= nowSec()))
                job = Job::Validate;
        }
        firstPass = false;

        if (job != Job::None && getState() != State::NotConfigured)
        {
            busy.store (true); notify();
            bool net = false;
            auto* body = new DynamicObject();
            body->setProperty ("deviceId", getDeviceId());

            if (job == Job::Activate)
            {
                body->setProperty ("email", e); body->setProperty ("key", k);
                body->setProperty ("deviceName", getDeviceName());
                auto r = post ("licenseActivate", body, net);
                String msg;
                if (! net) msg = "Sem conexao com o servidor de licencas. Verifique a internet e tente novamente.";
                else if ((bool) r["ok"] && acceptToken (r["payload"].toString(), r["signature"].toString()))
                {
                    { const ScopedLock sl (lock); key = k; }
                    saveLocal();
                    msg = "Licenca ativada com sucesso neste computador.";
                }
                else if ((bool) r["ok"]) msg = "Resposta do servidor com assinatura invalida. Ativacao recusada.";
                else msg = r["message"].toString().isNotEmpty() ? r["message"].toString() : String ("Ativacao recusada.");
                const ScopedLock sl (lock);
                message = msg;
            }
            else
            {
                String curEmail, curKey;
                { const ScopedLock sl (lock); curEmail = email; curKey = key; }
                body->setProperty ("email", curEmail); body->setProperty ("key", curKey);
                auto r = post (job == Job::Deactivate ? "licenseDeactivate" : "licenseValidate", body, net);

                if (job == Job::Deactivate)
                {
                    if (! net) { const ScopedLock sl (lock); message = "Sem conexao: a desativacao precisa de internet para liberar a vaga deste computador."; }
                    else if ((bool) r["ok"]) { clearLocal(); const ScopedLock sl (lock); key.clear(); message = "Licenca desativada neste computador. A vaga foi liberada."; }
                    else { const ScopedLock sl (lock); message = r["message"].toString(); }
                }
                else if (net)   // offline: keep the signed authorization until it expires
                {
                    if ((bool) r["ok"]) { if (acceptToken (r["payload"].toString(), r["signature"].toString())) saveLocal(); }
                    else
                    {
                        const auto code = r["code"].toString();
                        if (code == "revoked" || code == "invalid_key" || code == "device_removed")
                        {
                            clearLocal();
                            const ScopedLock sl (lock);
                            revoked = code == "revoked";
                            message = r["message"].toString();
                        }
                    }
                }
            }
            busy.store (false);
            notify();
        }
        wake.wait (job == Job::None ? 60 * 60 * 1000 : 60 * 1000);   // hourly check; retries after failures
    }
}
