#include "ActivationPanel.h"

using namespace juce;

namespace
{
const Colour purple (0xffa646ff), bg (0xf0050407), cardBg (0xff111016), text (0xffe9e4f2), dim (0xff8f88a0);
}

ActivationPanel::ActivationPanel (LicenseManager& m) : lm (m)
{
    auto setupLabel = [this] (Label& l, const String& t, float size, Colour c)
    {
        l.setText (t, dontSendNotification);
        l.setFont (FontOptions (size, Font::bold));
        l.setColour (Label::textColourId, c);
        addAndMakeVisible (l);
    };
    setupLabel (title, "ATIVACAO DA LICENCA", 18.0f, text);
    setupLabel (emailLbl, "E-MAIL DA COMPRA", 13.0f, dim);
    setupLabel (keyLbl, "CHAVE DE LICENCA", 13.0f, dim);
    setupLabel (status, "", 15.0f, text);
    setupLabel (info, "", 13.0f, dim);
    status.setJustificationType (Justification::centred);
    info.setJustificationType (Justification::centred);
    info.setMinimumHorizontalScale (0.7f);

    for (auto* f : { &emailField, &keyField })
    {
        f->setFont (FontOptions (16.0f));
        f->setColour (TextEditor::backgroundColourId, Colours::black);
        f->setColour (TextEditor::textColourId, text);
        f->setColour (TextEditor::outlineColourId, Colour (0xff2b2633));
        f->setColour (TextEditor::focusedOutlineColourId, purple);
        f->setIndents (10, 8);
        addAndMakeVisible (f);
    }
    emailField.setTextToShowWhenEmpty ("comprador@email.com", dim);
    keyField.setTextToShowWhenEmpty ("MXAU-XXXXX-XXXXX-XXXXX-XXXXX", dim);
    emailField.setText (lm.getEmail(), false);

    activateBtn.setColour (TextButton::buttonColourId, purple);
    activateBtn.onClick = [this]
    {
        const auto e = emailField.getText().trim(), k = keyField.getText().trim();
        if (! e.containsChar ('@') || k.length() < 10) { info.setText ("Informe o e-mail da compra e a chave de licenca.", dontSendNotification); return; }
        lm.activate (e, k);
        refresh();
    };
    deactivateBtn.onClick = [this] { lm.deactivate(); refresh(); };
    checkBtn.onClick = [this] { lm.revalidateNow(); refresh(); };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    for (auto* b : { &activateBtn, &deactivateBtn, &checkBtn, &closeBtn }) addAndMakeVisible (b);
    refresh();
}

ActivationPanel::~ActivationPanel() = default;

void ActivationPanel::refresh()
{
    using S = LicenseManager::State;
    const auto st = lm.getState();
    const bool ok = lm.isLicensed();
    status.setText (String (ok ? "\xe2\x97\x8f  " : "\xe2\x97\x8b  ") + lm.getStatusText(), dontSendNotification);
    status.setColour (Label::textColourId, ok ? Colour (0xff3ee07a) : Colour (0xffff5a6a));
    auto msg = lm.isBusy() ? String ("Comunicando com o servidor de licencas...") : lm.getLastMessage();
    if (st == S::NotConfigured) msg = "Este build nao tem a chave publica de licenciamento (LicenseConfig.h).";
    info.setText (msg, dontSendNotification);
    const bool busy = lm.isBusy();
    activateBtn.setEnabled (! busy && st != S::NotConfigured);
    deactivateBtn.setEnabled (! busy && ok);
    checkBtn.setEnabled (! busy && ok);
    closeBtn.setVisible (ok);
    emailField.setEnabled (! ok); keyField.setEnabled (! ok);
    if (ok && emailField.getText().isEmpty()) emailField.setText (lm.getEmail(), false);
    if (ok) keyField.setText ("****************", false); else if (keyField.getText().startsWith ("*")) keyField.clear();
}

void ActivationPanel::paint (Graphics& g)
{
    g.fillAll (bg);
    g.setColour (purple.withAlpha (0.25f));
    g.fillRoundedRectangle (card.expanded (6.0f), 16.0f);
    g.setColour (cardBg);
    g.fillRoundedRectangle (card, 12.0f);
    g.setColour (purple.withAlpha (0.8f));
    g.drawRoundedRectangle (card, 12.0f, 1.5f);

    // logo: neon "M" + MIX AURA / AUTO TUNE
    auto top = card.reduced (32.0f, 24.0f).removeFromTop (70.0f);
    g.setColour (purple);
    g.setFont (FontOptions (64.0f, Font::bold | Font::italic));
    g.drawText ("M", top.removeFromLeft (64.0f), Justification::centredLeft);
    top.removeFromLeft (12.0f);
    g.setFont (FontOptions (26.0f, Font::bold));
    g.setColour (text);
    g.drawText ("MIX AURA", top.removeFromTop (34.0f), Justification::bottomLeft);
    g.setColour (purple);
    g.drawText ("AUTO TUNE", top, Justification::topLeft);
}

void ActivationPanel::resized()
{
    card = getLocalBounds().toFloat().withSizeKeepingCentre (jmin (560.0f, getWidth() - 40.0f), jmin (500.0f, getHeight() - 40.0f));
    auto r = card.reduced (32.0f, 24.0f).toNearestInt();
    r.removeFromTop (84);
    title.setBounds (r.removeFromTop (26));
    r.removeFromTop (8);
    emailLbl.setBounds (r.removeFromTop (18)); emailField.setBounds (r.removeFromTop (38)); r.removeFromTop (10);
    keyLbl.setBounds (r.removeFromTop (18));   keyField.setBounds (r.removeFromTop (38));   r.removeFromTop (16);
    auto row = r.removeFromTop (40);
    activateBtn.setBounds (row.removeFromLeft (row.getWidth() / 2 - 6)); row.removeFromLeft (12);
    deactivateBtn.setBounds (row);
    r.removeFromTop (12);
    status.setBounds (r.removeFromTop (24));
    info.setBounds (r.removeFromTop (40));
    auto bottom = r.removeFromBottom (32);
    checkBtn.setBounds (bottom.removeFromLeft (150));
    closeBtn.setBounds (bottom.removeFromRight (110));
}
