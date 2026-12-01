#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Licensing/LicenseManager.h"

/** MIX AURA activation screen (black / neon purple). Shown over the editor while unlicensed. */
class ActivationPanel : public juce::Component
{
public:
    explicit ActivationPanel (LicenseManager&);
    ~ActivationPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    std::function<void()> onClose;

private:
    LicenseManager& lm;
    juce::Label title, emailLbl, keyLbl, status, info;
    juce::TextEditor emailField, keyField;
    juce::TextButton activateBtn { "ATIVAR" }, deactivateBtn { "DESATIVAR LICENCA" }, checkBtn { "VALIDAR AGORA" }, closeBtn { "FECHAR" };
    juce::Rectangle<float> card;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ActivationPanel)
};
