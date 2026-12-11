/*
Copyright 2023 zeromake

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
*/

#pragma once

#include <SDL3/SDL_events.h>

#include <borealis/core/event.hpp>
#include <borealis/core/ime.hpp>

namespace brls
{
class SDLImeManager : public ImeManager
{
  public:
    SDLImeManager(Event<SDL_Event*>* event);

    bool openForText(
        std::function<void(std::string)> f,
        std::string headerText  = "",
        std::string subText     = "",
        int maxStringLength     = 32,
        std::string initialText = "",
        int kbdDisableBitmask   = KeyboardKeyDisableBitmask::KEYBOARD_DISABLE_NONE
    ) override;

    bool openForNumber(
        std::function<void(long)> f,
        std::string headerText  = "",
        std::string subText     = "",
        int maxStringLength     = 18,
        std::string initialText = "",
        std::string leftButton  = "",
        std::string rightButton = "",
        int kbdDisableBitmask   = KeyboardKeyDisableBitmask::KEYBOARD_DISABLE_NONE
    ) override;

    void openInputDialog(
        const std::function<void(std::string)>& cb,
        const std::string& headerText,
        const std::string& subText,
        size_t maxStringLength         = 50,
        const std::string& initialText = ""
    );

    bool supportsInline() const override;
    bool beginInlineText(const InlineTextConfig& config) override;
    void endInlineText() override;
    bool isInlineTextActive() const override { return m_inlineActive; }
    void updateInlineCaret() override;

  private:
    Event<SDL_Event*>* m_event;

    // Inline session state
    InlineTextConfig m_inlineConfig;
    bool m_inlineActive = false;
    bool m_inlineHooked = false;
    bool m_dialogActive = false;
    bool m_inlinePreeditActive = false;
    void clearInlinePreedit();
    void handleInlineEvent(SDL_Event* e);
    void handleInlineKey(int key, short mods);

    int m_cursor;
    std::string m_inputBuffer;
    std::string m_editingBuffer;

    bool m_isEditing = false; // 是否正在编辑文字

    // Short gamepad block while typing, released by a delayed task or early by releaseTypingBlock()
    uint32_t m_typingBlockHandle = 0;
    size_t m_typingBlockDelay    = 0;
    void releaseTypingBlock();
};
}