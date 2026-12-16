#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <cmath>

namespace cyfrin::ui
{
namespace
{
constexpr int dialogInset = 24;
constexpr int headingHeight = 60;
constexpr int actionHeight = 32;
constexpr int actionGap = 8;
const Colour destructiveFill(0xff653029), destructiveText(0xffffc5b8);
}

StudioAlertWindow::StudioAlertWindow(const String& title, const String& message, juce::MessageBoxIconType icon,
                                     juce::Component* associatedComponent)
    : AlertWindow(title, message, icon, associatedComponent), anchor(associatedComponent)
{
    setLookAndFeel(&modalLook());
    viewport.setViewedComponent(&form, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(8);
    viewport.setExplicitFocusOrder(1);
    addAndMakeVisible(viewport);
    messageLabel.setText(message, juce::dontSendNotification);
    messageLabel.setFont(font(14.0f));
    messageLabel.setColour(juce::Label::textColourId, secondary);
    messageLabel.setJustificationType(juce::Justification::topLeft);
    messageLabel.setBorderSize({});
    messageLabel.setMinimumHorizontalScale(1.0f);
    messageLabel.setAccessible(false); // AlertWindow already exposes the full message to assistive technology.
    form.addChildComponent(messageLabel);
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

StudioAlertWindow::~StudioAlertWindow()
{
    juce::Desktop::getInstance().removeFocusChangeListener(this);
}

void StudioAlertWindow::addTextEditor(const String& name, const String& value, const String& label, FieldWidth width)
{
    auto editor = std::make_unique<juce::TextEditor>(name);
    editor->setFont(font(14.0f));
    centreTextInput(*editor, 9);
    editor->setSelectAllWhenFocused(true);
    editor->setEscapeAndReturnKeysConsumed(false);
    editor->setText(value, false);
    addField(std::move(editor), label, width);
}

void StudioAlertWindow::addComboBox(const String& name, const juce::StringArray& items, const String& label)
{
    auto combo = std::make_unique<juce::ComboBox>(name);
    combo->setColour(juce::ComboBox::backgroundColourId, recessed);
    combo->setColour(juce::ComboBox::outlineColourId, border);
    combo->addItemList(items, 1);
    combo->setSelectedItemIndex(0, juce::dontSendNotification);
    addField(std::move(combo), label, FieldWidth::automatic);
}

juce::TextEditor* StudioAlertWindow::getTextEditor(const String& name) const
{
    return dynamic_cast<juce::TextEditor*>(findField(name));
}

String StudioAlertWindow::getTextEditorContents(const String& name) const
{
    if (auto* editor = getTextEditor(name))
        return editor->getText();
    return {};
}

juce::ComboBox* StudioAlertWindow::getComboBoxComponent(const String& name) const
{
    return dynamic_cast<juce::ComboBox*>(findField(name));
}

void StudioAlertWindow::addButton(const String& name, int result, const juce::KeyPress& shortcut,
                                  const juce::KeyPress& alternateShortcut)
{
    AlertWindow::addButton(name, result, shortcut, alternateShortcut);
    fitToDisplay();
}

void StudioAlertWindow::addDestructiveButton(const String& name, int result, const juce::KeyPress& shortcut)
{
    addButton(name, result, shortcut);
    destructiveButton = getButton(getNumButtons() - 1);
    resized();
}

void StudioAlertWindow::enterModalState(bool shouldTakeKeyboardFocus, juce::ModalComponentManager::Callback* callback,
                                        bool deleteWhenDismissed)
{
    const juce::Component::SafePointer<StudioAlertWindow> safe(this);
    AlertWindow::enterModalState(shouldTakeKeyboardFocus, callback, deleteWhenDismissed);
    if (safe != nullptr && shouldTakeKeyboardFocus && !safe->fields.empty())
        safe->fields.front()->control->grabKeyboardFocus();
}

void StudioAlertWindow::addField(std::unique_ptr<juce::Component> control, const String& label, FieldWidth width)
{
    auto field = std::make_unique<Field>();
    field->width = width;
    field->label.setText(label, juce::dontSendNotification);
    field->label.setFont(font(12.0f, true));
    field->label.setColour(juce::Label::textColourId, secondary);
    field->label.setBorderSize({});
    field->label.setAccessible(false);
    field->control = std::move(control);
    field->control->setTitle(label);
    field->control->setExplicitFocusOrder(static_cast<int>(fields.size()) + 1);
    form.addAndMakeVisible(field->label);
    form.addAndMakeVisible(*field->control);
    fields.push_back(std::move(field));
}

juce::Component* StudioAlertWindow::findField(const String& name) const
{
    for (const auto& field : fields)
        if (field->control->getName() == name)
            return field->control.get();
    return nullptr;
}

int StudioAlertWindow::layoutContent(int width, bool apply)
{
    constexpr int columnGap = 16, fieldGap = 12;
    constexpr int labelHeight = 16, fieldHeight = 32, labelGap = 4;
    const auto twoColumns = fields.size() >= 6 && width >= 464;
    int y = 0;
    if (const auto& message = messageLabel.getText(); message.isNotEmpty())
    {
        juce::AttributedString text;
        text.append(message, messageLabel.getFont());
        juce::TextLayout layout;
        layout.createLayout(text, static_cast<float>(std::max(1, width)));
        const auto height = static_cast<int>(std::ceil(layout.getHeight())) + 4;
        if (apply)
        {
            messageLabel.setBounds(0, 0, width, height);
            messageLabel.setVisible(true);
        }
        y += height + (fields.empty() ? 0 : 14);
    }

    const auto place = [&](Field& field, int x, int fieldWidth)
    {
        if (apply)
        {
            field.label.setBounds(x, y, fieldWidth, labelHeight);
            field.control->setBounds(x, y + labelHeight + labelGap, fieldWidth, fieldHeight);
        }
    };
    for (std::size_t i = 0; i < fields.size();)
    {
        auto& first = *fields[i++];
        if (twoColumns && first.width == FieldWidth::automatic
            && i < fields.size() && fields[i]->width == FieldWidth::automatic)
        {
            const auto leftWidth = (width - columnGap) / 2;
            place(first, 0, leftWidth);
            place(*fields[i++], leftWidth + columnGap, width - leftWidth - columnGap);
        }
        else
        {
            place(first, 0, width);
        }
        y += labelHeight + labelGap + fieldHeight + fieldGap;
    }
    return fields.empty() ? y : y - fieldGap;
}

void StudioAlertWindow::visibilityChanged()
{
    if (isVisible())
        fitToDisplay();
    AlertWindow::visibilityChanged();
}

void StudioAlertWindow::fitToDisplay()
{
    const auto monitor = anchor != nullptr ? anchor->getParentMonitorArea() : getParentMonitorArea();
    const auto scale = getDesktopScaleFactor() / juce::Desktop::getInstance().getGlobalScaleFactor();
    const auto available = monitor / std::max(1.0f, scale);
    const auto preferredWidth = fields.size() >= 6 ? 624 : (getNumButtons() > 3 ? 530 : 436);
    const auto width = std::min(preferredWidth, std::max(220, available.getWidth() - 32));
    const auto contentHeight = layoutContent(width - 2 * dialogInset, false);
    const auto height = headingHeight + contentHeight + 18 + layoutActions(width, false);
    centreAroundComponent(anchor.getComponent(), width, std::min(height, std::max(160, available.getHeight() - 32)));
    resized();
}

int StudioAlertWindow::layoutActions(int dialogWidth, bool apply)
{
    std::vector<juce::Button*> buttons;
    for (int i = 0; i < getNumButtons(); ++i)
        buttons.push_back(getButton(i));
    const auto rank = [](const juce::Button* button)
    {
        return button->getCommandID() == 1 ? 2 : button->getCommandID() == 0 ? 1 : 0;
    };
    std::stable_sort(buttons.begin(), buttons.end(), [&](const auto* a, const auto* b) { return rank(a) < rank(b); });
    const auto right = dialogWidth - dialogInset;
    auto x = right;
    auto y = getHeight() - 15 - actionHeight;
    auto rows = 1;
    for (std::size_t i = buttons.size(); i > 0; --i)
    {
        auto& button = *buttons[i - 1];
        const auto textWidth = juce::GlyphArrangement::getStringWidthInt(font(13.0f), button.getName());
        const auto width = std::min(std::max(72, textWidth + 26), std::max(1, right - dialogInset));
        if (x != right && x - width < dialogInset)
        {
            x = right;
            y -= actionHeight + actionGap;
            ++rows;
        }
        if (apply)
        {
            const auto primary = button.getCommandID() == 1 || buttons.size() == 1;
            const auto destructive = &button == destructiveButton;
            button.setColour(juce::TextButton::buttonColourId,
                destructive ? destructiveFill : primary ? accent.darker(0.15f) : raised);
            button.setColour(juce::TextButton::textColourOffId, destructive ? destructiveText : primary ? background : foreground);
            button.setExplicitFocusOrder(static_cast<int>(i) + 1);
            button.setBounds(x - width, y, width, actionHeight);
        }
        x -= width + actionGap;
    }
    return buttons.empty() ? 0 : rows * actionHeight + (rows - 1) * actionGap + 28;
}

void StudioAlertWindow::resized()
{
    footerTop = getHeight() - layoutActions(getWidth(), true);
    auto body = getLocalBounds().withTrimmedTop(headingHeight).withBottom(footerTop - 12).reduced(dialogInset, 0);
    viewport.setBounds(body);
    auto width = viewport.getWidth();
    const auto needsScroll = layoutContent(width, false) > viewport.getHeight();
    if (needsScroll)
        width -= viewport.getScrollBarThickness();
    viewport.setWantsKeyboardFocus(needsScroll && fields.empty());
    width = std::max(1, width);
    form.setSize(width, layoutContent(width, true));
}

void StudioAlertWindow::globalFocusChanged(juce::Component* focused)
{
    if (focused != nullptr && form.isParentOf(focused))
    {
        const auto bounds = form.getLocalArea(focused, focused->getLocalBounds());
        const auto view = viewport.getViewArea();
        if (bounds.getY() < view.getY())
            viewport.setViewPosition(0, bounds.getY() - 4);
        else if (bounds.getBottom() > view.getBottom())
            viewport.setViewPosition(0, bounds.getBottom() - view.getHeight() + 4);
    }
}

void StudioAlertWindow::paint(Graphics& graphics)
{
    const auto bounds = getLocalBounds().toFloat();
    graphics.setColour(panel);
    graphics.fillRoundedRectangle(bounds, 5.0f);
    drawOutline(graphics, bounds, 5.0f, border, 1.0f);
    auto heading = getLocalBounds().removeFromTop(headingHeight - 8).reduced(dialogInset, 0);
    if (const auto icon = getAlertType(); icon != juce::MessageBoxIconType::NoIcon)
    {
        const auto badge = heading.removeFromLeft(24).withSizeKeepingCentre(24, 24);
        const auto warning = icon == juce::MessageBoxIconType::WarningIcon;
        graphics.setColour(warning ? destructiveFill : amberDark);
        graphics.fillRoundedRectangle(badge.toFloat(), 4.0f);
        drawText(graphics, warning ? "!" : icon == juce::MessageBoxIconType::QuestionIcon ? "?" : "i",
                 badge, 15.0f, warning ? destructiveText : accent, juce::Justification::centred, true);
        heading.removeFromLeft(10);
    }
    drawText(graphics, getName(), heading, 21.0f, foreground, juce::Justification::centredLeft, true);
    if (getNumButtons() > 0)
        drawDivider(graphics, static_cast<float>(dialogInset), static_cast<float>(getWidth() - dialogInset),
                    static_cast<float>(footerTop));
}
} // namespace cyfrin::ui
