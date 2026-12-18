/*
    Copyright 2019-2020 natinusala
    Copyright 2019 p-sam
    Copyright 2020 WerWolv
    Copyright 2021 XITRIX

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

#include <stdio.h>
#include <stdlib.h>
#include <yoga/event/event.h>

#include <algorithm>
#include <borealis/core/application.hpp>
#include <borealis/core/font.hpp>
#include <borealis/core/i18n.hpp>
#include <borealis/core/thread.hpp>
#include <borealis/core/time.hpp>
#include <borealis/core/util.hpp>
#include <borealis/views/bottom_bar.hpp>
#include <borealis/views/button.hpp>
#include <borealis/views/cells/cell_bool.hpp>
#include <borealis/views/cells/cell_input.hpp>
#include <borealis/views/cells/cell_radio.hpp>
#include <borealis/views/cells/cell_selector.hpp>
#include <borealis/views/cells/cell_slider.hpp>
#include <borealis/views/debug_layer.hpp>
#include <borealis/views/header.hpp>
#include <borealis/views/hint.hpp>
#include <borealis/views/image.hpp>
#include <borealis/views/progress_spinner.hpp>
#include <borealis/views/rectangle.hpp>
#include <borealis/views/recycler.hpp>
#include <borealis/views/sidebar.hpp>
#include <borealis/views/slider.hpp>
#include <borealis/views/tab_frame.hpp>
#include <borealis/views/widgets/account.hpp>
#include <borealis/views/widgets/battery.hpp>
#include <borealis/views/widgets/gamepad.hpp>
#include <borealis/views/widgets/wireless.hpp>
#include <memory>
#include <set>
#include <string>
#include <utility>

#define BUTTOM_REPEAT_TRIGGER 250000 // 250ms
#define BUTTON_REPEAT_DELAY 100000   // 100 ms

namespace brls
{

namespace
{
    class InputBlockGuard
    {
      public:
        explicit InputBlockGuard(uint32_t handle) : m_handle(handle) {}
        ~InputBlockGuard() { release(); }
        InputBlockGuard(const InputBlockGuard&)            = delete;
        InputBlockGuard& operator=(const InputBlockGuard&) = delete;

        void release()
        {
            if (m_handle == 0)
                return;
            Application::unblockInputs(m_handle);
            m_handle = 0;
        }

      private:
        uint32_t m_handle;
    };
} // namespace

bool Application::init()
{
    Application::inited        = false;
    Application::interactive   = false;
    Application::quitRequested = false;

    if (Application::ORIGINAL_WINDOW_WIDTH == 0)
        Application::ORIGINAL_WINDOW_WIDTH = 1280;
    if (Application::ORIGINAL_WINDOW_HEIGHT == 0)
        Application::ORIGINAL_WINDOW_HEIGHT = 720;

    // Init platform
    Application::platform            = Platform::createPlatform();
    Application::notificationManager = new NotificationManager();

    if (!Application::platform)
    {
        fatal("Did not find a valid platform");
        return false;
    }

    Logger::info("Using platform {}", platform->getName());

    // Init i18n
    loadTranslations();

    Threading::start();

    Application::interactive = true;
    Application::inited      = true;

    return true;
}

void Application::createWindow(const std::string& windowTitle)
{
    if (!Application::inited)
    {
        fatal("Please call brls::Application::init() before calling brls::Application::createWindow().");
        return;
    }

    if (VideoContext::sizeW == 0 || VideoContext::sizeH == 0)
    {
        // Create a window with a default size and position
        Application::getPlatform()->createWindow(windowTitle, ORIGINAL_WINDOW_WIDTH, ORIGINAL_WINDOW_HEIGHT);
    }
    else
    {
        // Creates a window based on the window position and size data from the last non-full-screen mode
        Application::getPlatform()->createWindow(
            windowTitle, VideoContext::sizeW, VideoContext::sizeH, VideoContext::posX, VideoContext::posY
        );
    }

    // Load most commonly used sounds
    AudioPlayer* audioPlayer = Application::getAudioPlayer();
    for (enum Sound sound : {
             SOUND_FOCUS_CHANGE,
             SOUND_FOCUS_ERROR,
             SOUND_CLICK,
         })
        audioPlayer->load(sound);

    // Init rng
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    // Init static variables
    Application::currentFocus = nullptr;
    Application::title        = windowTitle;

    // Init yoga
    Application::getYogaConfig();
    using namespace facebook;

    facebook::yoga::Event::subscribe(
        [](YGNodeConstRef node, facebook::yoga::Event::Type eventType, facebook::yoga::Event::Data eventData)
        {
            View* view = (View*) YGNodeGetContext(node);

            if (!view)
                return;

            if (eventType == facebook::yoga::Event::NodeLayout)
                view->onLayout();
        }
    );

    // Load fonts and setup fallbacks
    Application::platform->getFontLoader()->loadFonts();

    // Register built-in XML views
    Application::registerBuiltInXMLViews();

    Application::getWindowCreationDoneEvent()->fire();

    Application::backgroundColor = Application::getTheme().getColor("brls/clear");
}

bool Application::mainLoop() { return Application::platform->runLoop(internalMainLoop); }

bool Application::internalMainLoop()
{
    const bool interactive = Application::interactive;

    // Frame pacing.
    // On Android, the choreographer callback handles frame skipping instead.
#ifndef __ANDROID__
    if (!interactive)
    {
        if (Application::frameStartTime > 0)
        {
            Time deadline = Application::frameStartTime + (Time) (Application::getDeactivatedFrameTime() * 1000000.0);
            waitUntilUsec(deadline);
        }
    }
    else if (Application::limitedFrameTime > 0 && Application::frameStartTime > 0 && VideoContext::swapInterval == 0)
    {
        // Foreground mode: spin-wait until the target frame interval has elapsed.
        Time deadline = Application::frameStartTime + Application::limitedFrameTime;
        waitUntilUsec(deadline);
    }
#endif

    Application::frameStartTime = getCPUTimeUsec();
    Application::updateFPS();
    Application::setActiveEvent(false);

    // Main loop callback
    if (!Application::platform->mainLoopIteration() || Application::quitRequested)
    {
        Application::getWindowShouldCloseEvent()->fire();
        Application::exit();
        return false;
    }

    if (interactive)
    {
        // Mouse and touch
        Application::processInput();

        // Animations
#ifndef SIMPLE_HIGHLIGHT
        updateHighlightAnimation();
#endif
        Ticking::updateTickings();

        // Render
        Application::frame();
    }

    // Run sync functions
    Threading::performSyncTasks();

    // Trigger RunLoop subscribers
    runLoopEvent.fire();

    // Free views deletion pool.
    // A view deletion might inserts other views to deletionPool
    std::deque<View*> undeletedViews;
    for (auto view : Application::deletionPool)
    {
        if (!view->isPtrLocked())
        {
            delete view;
        }
        else
        {
            undeletedViews.push_back(view);
            brls::Logger::verbose("Application: will delete view: {}", view->describe());
        }
    }
    Application::deletionPool = undeletedViews;

    return true;
}

void Application::updateFPS()
{
    static Time start   = getCPUTimeUsec();
    static size_t index = 0;

    index++;
    // update FPS every second
    if (Application::frameStartTime - start > 1000000)
    {
        Application::globalFPS = index;
        start                  = Application::frameStartTime;
        index                  = 0;
    }
}

void Application::processInput()
{
    static ControllerState oldControllerState = {};

    // Input
    static ControllerState controllerState = {};

    // Drops the highlight of focusBeforePress when a press landed on a view outside of it
    // and no gesture moved focus elsewhere.
    const auto unfocusIfPressedOutside = [](View* focusBeforePress, View* pressed)
    {
        // A press that moved focus elsewhere is already handled by giveFocus
        if (!focusBeforePress || Application::currentFocus != focusBeforePress)
            return;

        for (View* v = pressed; v; v = v->getParent())
            if (v == focusBeforePress)
                return;

        Application::giveFocus(nullptr);
    };

    std::vector<RawTouchState> rawTouch;
    RawMouseState rawMouse;

    InputManager* inputManager = Application::platform->getInputManager();
    inputManager->runloopStart();
    inputManager->updateTouchStates(&rawTouch);
    inputManager->updateMouseStates(&rawMouse);
    inputManager->updateUnifiedControllerState(&controllerState);

    if (isSwapInputKeys())
    {
        bool swapKeys[ControllerButton::_BUTTON_MAX];
        for (int i = 0; i < ControllerButton::_BUTTON_MAX; i++)
            swapKeys[i] = controllerState.buttons[InputManager::mapControllerState((ControllerButton) i)];

        for (int i = 0; i < ControllerButton::_BUTTON_MAX; i++)
            controllerState.buttons[i] = swapKeys[i];
    }

    std::vector<TouchState> touchState;
    for (auto& i : rawTouch)
    {
        auto old = std::find_if(
            std::begin(currentTouchState),
            std::end(currentTouchState),
            [rawTouch, &i](TouchState touch) { return touch.fingerId == i.fingerId; }
        );

        if (old != std::end(currentTouchState))
        {
            touchState.push_back(InputManager::computeTouchState(i, *old));
        }
        else
        {
            TouchState state;
            state.fingerId = i.fingerId;
            touchState.push_back(InputManager::computeTouchState(i, state));
        }
    }

    for (auto& i : currentTouchState)
    {
        if (i.phase == TouchPhase::NONE)
            continue;

        auto old
            = std::find_if(std::begin(rawTouch), std::end(rawTouch), [&i](RawTouchState touch) { return touch.fingerId == i.fingerId; });

        if (old == std::end(rawTouch))
        {
            touchState.push_back(InputManager::computeTouchState(RawTouchState(), i));
        }
    }

    for (auto& i : touchState)
    {
        if (i.phase == TouchPhase::NONE || (!i.view && Application::isInputBlocked(InputType::TOUCH)))
        {
            continue;
        }

        if (i.phase == TouchPhase::START)
        {
            Point position = i.position;
            Application::setInputType(InputType::TOUCH);
            Application::setDrawCoursor(false);

            // Search for first responder, which will be the root of recognition tree
            if (!Application::activitiesStack.empty())
                i.view = Application::activitiesStack[Application::activitiesStack.size() - 1]->getContentView()->hitTest(position);
        }

        View* focusBeforePress = Application::currentFocus;

        if (i.view && i.phase != TouchPhase::NONE)
        {
            Sound sound = i.view->gestureRecognizerRequest(i, MouseState(), i.view);
            if (i.phase == TouchPhase::START)
                unfocusIfPressedOutside(focusBeforePress, i.view);
            float pitch = 1;
            if (sound == SOUND_TOUCH)
            {
                // Play touch sound with random pitch
                pitch = (rand() % 10) / 10.0f + 1.0f;
            }
            Application::getAudioPlayer()->play(sound, pitch);
        }
    }
    currentTouchState = touchState;

    MouseState mouseState = InputManager::computeMouseState(rawMouse, currentMouseState);
    if (Application::isInputBlocked(InputType::TOUCH))
    {
        mouseState.view         = nullptr;
        mouseState.leftButton   = TouchPhase::NONE;
        mouseState.middleButton = TouchPhase::NONE;
        mouseState.rightButton  = TouchPhase::NONE;
        mouseState.offset       = { 0, 0 };
        mouseState.scroll       = { 0, 0 };
    }
    else
    {
        bool hasActivity
            = (mouseState.offset.x != 0 || mouseState.offset.y != 0 || mouseState.scroll.x != 0 || mouseState.scroll.y != 0
               || mouseState.leftButton != TouchPhase::NONE || mouseState.middleButton != TouchPhase::NONE
               || mouseState.rightButton != TouchPhase::NONE);

        if (hasActivity)
        {
            Application::setInputType(InputType::TOUCH);
            Application::setDrawCoursor(true);
        }

        // Determine hovered view each frame to support hover enter/leave and idle hover
        Point position = mouseState.position;

        bool hasActiveButtonGesture
            = (mouseState.leftButton == TouchPhase::STAY || mouseState.middleButton == TouchPhase::STAY
               || mouseState.rightButton == TouchPhase::STAY);
        if (!hasActiveButtonGesture || mouseState.view == nullptr)
        {
            // Search for first responder, which will be the root of recognition tree
            if (!Application::activitiesStack.empty())
            {
                mouseState.view
                    = Application::activitiesStack[Application::activitiesStack.size() - 1]->getContentView()->hitTest(position);
            }
        }
    }

    // Leave only the part of the old hover chain the pointer actually left; shared ancestors stay hovered.
    if (currentMouseState.view && currentMouseState.view != mouseState.view)
    {
        View* oldHover = currentMouseState.view;

        View* shared = nullptr;
        for (View* candidate = oldHover; candidate && !shared; candidate = candidate->getParent())
        {
            for (View* inner = mouseState.view; inner; inner = inner->getParent())
            {
                if (inner == candidate)
                {
                    shared = candidate;
                    break;
                }
            }
        }

        for (View* left = oldHover; left && left != shared; left = left->getParent())
        {
            for (GestureRecognizer* recognizer : left->getGestureRecognizers())
            {
                recognizer->interrupt(false);
                recognizer->pointerLeave();
            }
        }
    }

    currentMouseState = mouseState;

    if (mouseState.view)
    {
        View* focusBeforePress = Application::currentFocus;
        Sound sound            = mouseState.view->gestureRecognizerRequest(TouchState(), mouseState, mouseState.view);
        if (mouseState.leftButton == TouchPhase::START)
            unfocusIfPressedOutside(focusBeforePress, mouseState.view);
        float pitch = 1;
        if (sound == SOUND_TOUCH)
        {
            // Play touch sound with random pitch
            pitch = (rand() % 10) / 10.0f + 1.0f;
        }
        Application::getAudioPlayer()->play(sound, pitch);
    }

    // Trigger controller events
    bool repeating = false;
    Time cpuTime   = getCPUTimeUsec();

    for (int i = 0; i < _BUTTON_MAX; i++)
    {
        if (controllerState.buttons[i])
        {
            repeating = controllerState.repeatingButtonStop[i] > 0 && cpuTime > controllerState.repeatingButtonStop[i];

            if (repeating)
                controllerState.repeatingButtonStop[i] = cpuTime + BUTTON_REPEAT_DELAY;

            if (!oldControllerState.buttons[i])
                controllerState.repeatingButtonStop[i] = cpuTime + BUTTOM_REPEAT_TRIGGER;

            if (!oldControllerState.buttons[i] || repeating)
                Application::onControllerButtonPressed((enum ControllerButton) i, repeating);
        }
        else
        {
            controllerState.repeatingButtonStop[i] = 0;
        }
    }

    oldControllerState = controllerState;
}

Platform* Application::getPlatform() { return Application::platform; }

AudioPlayer* Application::getAudioPlayer() { return Application::platform->getAudioPlayer(); }

NotificationManager* Application::getNotificationManager() { return Application::notificationManager; }

void Application::quit() { Application::quitRequested = true; }

void Application::navigate(FocusDirection direction, bool repeating)
{
    // Dismiss if repeating the same
    if (repeating && Application::repetitionOldFocus == Application::currentFocus)
        return;

    Application::repetitionOldFocus = Application::currentFocus;

    // Dismiss navigation if input type was changed
    if (Application::setInputType(InputType::GAMEPAD))
        return;

    View* currentFocus = Application::currentFocus;

    // Do nothing if there is no current focus
    if (!currentFocus)
        return;

    View* nextFocus = nullptr;

    // Handle custom navigation routes
    // By View ptr
    if (currentFocus->hasCustomNavigationRouteByPtr(direction))
    {
        nextFocus = currentFocus->getCustomNavigationRoutePtr(direction);

        if (!nextFocus)
        {
            Logger::warning(
                "Tried to follow a navigation route that leads to a nullptr view! (from=\"{}\", direction={})",
                currentFocus->describe(),
                std::to_string((int) direction)
            );
        }
    }
    // By ID
    else if (currentFocus->hasCustomNavigationRouteById(direction))
    {
        std::string id = currentFocus->getCustomNavigationRouteId(direction);
        nextFocus      = currentFocus->getNearestView(id);

        if (!nextFocus)
        {
            Logger::warning(
                "Tried to follow a navigation route that leads to an unknown view ID! (from=\"{}\", direction={}, targetId=\"{}\")",
                currentFocus->describe(),
                std::to_string((int) direction),
                id
            );
        }
    }
    // Do nothing if current focus doesn't have a parent
    // (in which case there is nothing to traverse)
    else if (currentFocus->hasParent())
    {
        // Get next view to focus by traversing the views tree upwards
        nextFocus = currentFocus->getNextFocus(direction, currentFocus);
    }

    // No view to focus at the end of the traversal: wiggle and return
    if (!nextFocus)
    {
        Application::getAudioPlayer()->play(SOUND_FOCUS_ERROR);
        Application::currentFocus->shakeHighlight(direction);
        return;
    }

    // If new focus not the same as now, play sound and give it focus
    if (nextFocus->getDefaultFocus() && Application::getCurrentFocus() != nextFocus->getDefaultFocus()
        && nextFocus->getVisibility() == Visibility::VISIBLE)
    {
        enum Sound focusSound = nextFocus->getFocusSound();
        Application::getAudioPlayer()->play(focusSound);
        Application::giveFocus(nextFocus);
    }
    else
    {
        Application::currentFocus->shakeHighlight(direction);
    }
}

void Application::onControllerButtonPressed(enum ControllerButton button, bool repeating)
{
    if (Application::isInputBlocked(InputType::GAMEPAD))
    {
        Logger::verbose("onControllerButtonPressed: BLOCKED button={} repeating={} muteSounds={}", (int) button, repeating, muteSounds);
        if (!muteSounds)
            Application::getAudioPlayer()->play(Sound::SOUND_CLICK_ERROR);
        return;
    }

    // Actions
    if (Application::handleAction(button, repeating))
        return;

    // Navigation
    // Only navigate if the button hasn't been consumed by an action
    // (allows overriding DPAD buttons using actions)
    switch (button)
    {
        case BUTTON_NAV_DOWN:
            Application::navigate(FocusDirection::DOWN, repeating);
            return;
        case BUTTON_NAV_UP:
            Application::navigate(FocusDirection::UP, repeating);
            return;
        case BUTTON_NAV_LEFT:
            Application::navigate(FocusDirection::LEFT, repeating);
            return;
        case BUTTON_NAV_RIGHT:
            Application::navigate(FocusDirection::RIGHT, repeating);
            return;
        default:
            break;
    }

    Logger::verbose("onControllerButtonPressed: NO ACTION button={} repeating={}", (int) button, repeating);
    // Only play the error sound if no action applied
    Application::getAudioPlayer()->play(SOUND_CLICK_ERROR);
}

bool Application::setInputType(InputType type)
{
    if (type == Application::inputType)
        return false;

    Application::inputType = type;
    globalInputTypeChangeEvent.fire(type);

    if (type == InputType::GAMEPAD)
    {
        Application::setDrawCoursor(false);
        Application::currentFocus->onFocusGained();
    }

    return true;
}

View* Application::getCurrentFocus() { return Application::currentFocus; }

void Application::setAutomaticDeactivation(bool value) { Application::deactivatedBehavior = value; }

bool Application::getAutomaticDeactivation() { return Application::deactivatedBehavior; }

bool Application::hasActiveEvent()
{
#ifdef __SWITCH__
    // Switch does not support waiting for events
    return true;
#else
    if (!Application::deactivatedBehavior)
        return true;

    if (activeEvent || Application::frameStartTime - lastActiveTime < Application::deactivatedTime)
        return true;

    // Keep rendering while finite animations/timers are running (not repeating background timers)
    for (auto* ticking : Ticking::runningTickings)
    {
        if (dynamic_cast<FiniteTicking*>(ticking))
            return true;
    }

    return false;
#endif
}

void Application::setActiveEvent(bool value)
{
#ifndef __SWITCH__
    Application::activeEvent = value;
    if (value)
    {
        lastActiveTime = getCPUTimeUsec();
    }
#endif
}

void Application::setDeactivatedTime(int millisecond) { Application::deactivatedTime = millisecond * 1000; }

void Application::setDeactivatedFPS(int value) { Application::deactivatedFPS = value; }

int Application::getDeactivatedFPS() { return Application::deactivatedFPS; }

double Application::getDeactivatedFrameTime() { return 1.0 / Application::deactivatedFPS; }

bool Application::handleAction(char button, bool repeating)
{
    // Dismiss if input type was changed; an inline text session started by pointer/touch must still
    // receive Enter (submit) on the first press instead of having it swallowed by the switch.
    ImeManager* ime       = Application::getImeManager();
    const bool inlineText = ime && ime->isInlineTextActive();
    if (button == BUTTON_A && !inlineText && setInputType(InputType::GAMEPAD))
        return false;

    //    if (button == BUTTON_B && setInputType(InputType::GAMEPAD))
    //    {
    //        activitiesStack.back()->getContentView()->dismiss();
    //        return true;
    //    }

    if (Application::activitiesStack.empty())
        return false;

    View* hintParent = Application::currentFocus;
    std::set<enum ControllerButton> consumedButtons;

    if (!hintParent)
        hintParent = Application::activitiesStack[Application::activitiesStack.size() - 1]->getContentView();

    while (hintParent)
    {
        for (auto& action : hintParent->getActions())
        {
            if (action.button != static_cast<enum ControllerButton>(button))
                continue;

            if (consumedButtons.find(action.button) != consumedButtons.end())
                continue;

            if (action.available && (!repeating || action.allowRepeating))
            {
                if (action.actionListener(hintParent))
                {
                    setInputType(InputType::GAMEPAD);
                    if (button == BUTTON_A)
                        hintParent->playClickAnimation();

                    Application::getAudioPlayer()->play(action.sound);

                    consumedButtons.insert(action.button);
                }
            }
        }

        hintParent = hintParent->getParent();
    }

    return !consumedButtons.empty();
}

void Application::frame()
{
    VideoContext* videoContext = Application::platform->getVideoContext();

    // Frame context
    FrameContext frameContext = FrameContext();

    frameContext.pixelRatio = (float) Application::windowWidth / (float) Application::windowHeight;
    frameContext.vg         = Application::getNVGContext();
    frameContext.fontStash  = &Application::fontStash;
    frameContext.theme      = Application::getTheme();

    // Begin frame and clear
    videoContext->beginFrame();
    videoContext->clear(backgroundColor);
    float scaleFactor = videoContext->getScaleFactor();

    nvgBeginFrame(frameContext.vg, Application::windowWidth, Application::windowHeight, scaleFactor);
    nvgScale(frameContext.vg, Application::windowScale, Application::windowScale);

    std::vector<View*> viewsToDraw;

    // Draw all activities in the stack
    // until we find one that's not translucent
    for (size_t i = 0; i < Application::activitiesStack.size(); i++)
    {
        Activity* activity = Application::activitiesStack[Application::activitiesStack.size() - 1 - i];

        View* view = activity->getContentView();
        if (view)
            viewsToDraw.push_back(view);

        if (!activity->isTranslucent())
            break;
    }

    for (size_t i = 0; i < viewsToDraw.size(); i++)
    {
        View* view = viewsToDraw[viewsToDraw.size() - 1 - i];
        view->frame(&frameContext);
    }

    if (currentFocus && Application::getInputType() != InputType::TOUCH)
    {
        currentFocus->frameHighlight(&frameContext);
    }

    // Notifications
    Application::notificationManager->frame(&frameContext);

    if (isDrawCursor())
    {
        getPlatform()->getInputManager()->drawCursor(frameContext.vg);
    }

    if (debuggingViewEnabled)
    {
        if (!debugLayer)
            debugLayer = new DebugLayer();

        debugLayer->frame(&frameContext);
    }

    // End frame
    nvgResetTransform(Application::getNVGContext()); // scale
    nvgEndFrame(Application::getNVGContext());

    Application::platform->getVideoContext()->endFrame();
    postFrameEvent.fire();
}

void Application::exit()
{

    exitEvent.fire();
    Logger::info("Exiting...");

    Application::clear();

    // Free views deletion pool
    for (auto view : Application::deletionPool)
        delete view;

    Application::deletionPool.clear();

    Threading::stop();

    exitDoneEvent.fire();

    delete Application::notificationManager;
    delete Application::platform;
}

void Application::setGlobalQuit(bool enabled)
{
    Application::globalQuitEnabled = enabled;
    for (auto it = Application::activitiesStack.begin(); it != Application::activitiesStack.end(); ++it)
    {
        if (enabled)
            Application::gloablQuitIdentifier = (*it)->registerExitAction();
        else
            (*it)->unregisterAction(Application::gloablQuitIdentifier);
    }
}

void Application::setFPSStatus(bool enabled)
{
    Application::globalFPSToggleEnabled = enabled;
    if (!enabled)
        Application::globalFPS = 60;
}

bool Application::getFPSStatus() { return Application::globalFPSToggleEnabled; }

size_t Application::getFPS() { return Application::globalFPS; }

void Application::setLimitedFPS(size_t fps) { Application::limitedFrameTime = fps == 0 ? 0 : 1000000.0f / fps; }

void Application::setSwapInterval(int interval) { Application::platform->getVideoContext()->setSwapInterval(interval); }

void Application::notify(const std::string& text, size_t duration) { Application::notificationManager->notify(text, duration); }

void Application::giveFocus(View* view)
{
    View* oldFocus = Application::currentFocus;
    View* newFocus = view ? view->getDefaultFocus() : nullptr;

    if (oldFocus != newFocus && newFocus != nullptr)
    {
        if (oldFocus)
            oldFocus->onFocusLost();

        Application::currentFocus = newFocus;
        Application::globalFocusChangeEvent.fire(newFocus);

        if (newFocus)
        {
            newFocus->onFocusGained();
        }

        Application::globalHintsUpdateEvent.fire();
    }

    // Only for simulation of unfocus (removing higlight)
    if (!newFocus && oldFocus)
    {
        oldFocus->onFocusLost();
    }
}

void Application::releaseFocus(View* view)
{
    if (Application::currentFocus == view)
        Application::currentFocus = nullptr;
    if (Application::repetitionOldFocus == view)
        Application::repetitionOldFocus = nullptr;
}

bool Application::popActivity(TransitionAnimation animation, const std::function<void(void)>& cb, bool free)
{
    if (Application::activitiesStack.size() <= 1) // never pop the first activity
        return false;

    auto inputGuard = std::make_shared<InputBlockGuard>(Application::blockInputs());

    Activity* last = Application::activitiesStack[Application::activitiesStack.size() - 1];
    last->willDisappear(true);
    last->setInFadeAnimation(true);

    bool fade = animation == TransitionAnimation::FADE;

    Activity* toShow = nullptr;
    // Animate the old activity immediately
    if (Application::activitiesStack.size() > 1)
    {
        toShow = Application::activitiesStack[Application::activitiesStack.size() - 2];
        toShow->hide([]() {}, false, 0);
        toShow->onResume();
        toShow->show([]() {}, false, 0);
    }

    // Hide animation (and show previous activity, if any)
    last->hide(
        [last, cb, free, inputGuard]()
        {
            // last is not always the top of the stack, for example, during the animation, another activity is pushed
            bool removed = false;
            for (auto i = activitiesStack.begin(); i != activitiesStack.end(); ++i)
            {
                if (*i == last)
                {
                    Application::activitiesStack.erase(i);
                    removed = true;
                    break;
                }
            }

            // A concurrent pop of the same activity already removed it, scheduled its deletion and consumed
            // its focus entry; only release our block and notify.
            if (!removed)
            {
                inputGuard->release();
                cb();
                return;
            }

            brls::Logger::debug("Start delete top activity");
            if (free)
            {
                // Defer deletion to avoid crashing updateTickings loop if this callback
                // is triggered from an animation/Ticking.
                Threading::sync(
                    [last]()
                    {
                        delete last;
                        brls::Logger::debug("Top activity deleted");
                    }
                );
            }

            inputGuard->release();

            cb();

            // Then, give focus after pop is fully completed
            if (!Application::focusStack.empty())
            {
                View* newFocus = Application::focusStack.back();
                Activity* top  = Application::activitiesStack.empty() ? nullptr : Application::activitiesStack.back();

                if (newFocus && (!top || newFocus->getParentActivity() == top))
                {
                    Application::giveFocus(newFocus);
                }
                else if (top)
                {
                    Application::giveFocus(top->getContentView());
                }

                Application::focusStack.pop_back();
            }
        },
        fade,
        last->getShowAnimationDuration(animation)
    );

    return true;
}

bool Application::deleteActivity(Activity* activity)
{
    if (!activity || Application::activitiesStack.size() <= 1)
        return false;

    // Find the activity in the stack (excluding the first one)
    for (auto it = Application::activitiesStack.begin() + 1; it != Application::activitiesStack.end(); ++it)
    {
        if (*it == activity)
        {
            brls::Logger::debug("Deleting activity from stack");
            Application::activitiesStack.erase(it);
            delete activity;
            return true;
        }
    }

    return false;
}

std::vector<Activity*> Application::getActivitiesStack() { return activitiesStack; }

void Application::pushActivity(Activity* activity, bool replace, TransitionAnimation animation)
{
    auto inputGuard = std::make_shared<InputBlockGuard>(Application::blockInputs());

    // Deduplication by key: if an activity with the same non-empty key already
    // exists on the stack, remove it before pushing the new one.
    const std::string& newKey = activity->getKey();
    if (!newKey.empty())
    {
        for (auto it = Application::activitiesStack.begin(); it != Application::activitiesStack.end(); ++it)
        {
            if ((*it)->getKey() == newKey)
            {
                Activity* existing = *it;
                Application::activitiesStack.erase(it);
                existing->willDisappear(true);
                // Defer deletion so we don't invalidate any in-flight ticking.
                Threading::sync([existing]() { delete existing; });
                break;
            }
        }
    }

    // Focus: only stash current focus if we are NOT replacing the current activity
    if (!replace && !Application::activitiesStack.empty() && Application::currentFocus != nullptr)
    {
        Application::focusStack.push_back(Application::currentFocus);
    }

    // Clear current focus when replacing to prevent accessing freed memory
    if (replace)
    {
        Application::currentFocus = nullptr;
    }

    // Create the activity content view
    activity->setContentView(activity->createContentView());
    activity->onContentAvailable();
    activity->resizeToFitWindow();

    if (!Application::activitiesStack.empty())
    {
        Activity* last = Application::activitiesStack[Application::activitiesStack.size() - 1];
        last->onPause();
    }

    bool fadeIn = animation == TransitionAnimation::FADE || animation == TransitionAnimation::SLIDE_LEFT
                  || animation == TransitionAnimation::SLIDE_RIGHT;

    if (Application::globalQuitEnabled)
        Application::gloablQuitIdentifier = activity->registerExitAction();

    // Layout and prepare activity
    activity->willAppear(true);

    // replace activity
    auto replaceActivity = [replace]()
    {
        if (replace && Application::activitiesStack.size() > 1)
        {
            auto it = Application::activitiesStack.end();
            --it; // points to last
            --it; // points to second-to-last

            Activity* previousActivity = *it;
            Application::activitiesStack.erase(it);
            delete previousActivity;
        }
    };

    if (!fadeIn) // No animations
    {
        brls::Logger::debug("push activity to the stack");
        Application::activitiesStack.push_back(activity);
        replaceActivity();
        inputGuard->release();
    }
    else
    {
        activity->hide([]() {}, false, 0);

        brls::Logger::debug("push activity to the stack");
        Application::activitiesStack.push_back(activity);
        float duration = activity->getShowAnimationDuration(animation);
        activity->show(
            [replaceActivity, inputGuard]()
            {
                replaceActivity();
                inputGuard->release();
            },
            duration > 0,
            duration
        );
    }

    Application::giveFocus(activity->getDefaultFocus());
}

void Application::clear()
{
    for (Activity* activity : Application::activitiesStack)
    {
        activity->willDisappear(true);
        delete activity;
    }

    Application::activitiesStack.clear();
}

Theme Application::getTheme()
{
    if (Application::getThemeVariant() == ThemeVariant::LIGHT)
        return Theme::getLightTheme();
    else
        return Theme::getDarkTheme();
}

ThemeVariant Application::getThemeVariant() { return Application::platform->getThemeVariant(); }

ImeManager* Application::getImeManager() { return Application::platform->getImeManager(); }

std::string Application::getLocale() { return Application::getPlatform()->getLocale(); }

void Application::addToFreeQueue(View* view)
{
    if (std::binary_search(deletionPool.cbegin(), deletionPool.cend(), view))
        return;

    brls::Logger::verbose("Application::addToFreeQueue {}", view->describe());

    Application::deletionPool.push_back(view);
}

void Application::tryDeinitFirstResponder(View* view)
{
    if (!view)
        return;

    // Interrupt current gestures if presented
    for (size_t i = 0; i < currentTouchState.size(); i++)
    {
        if (currentTouchState[i].view == view)
        {
            currentTouchState[i].view->interruptGestures(false);
            currentTouchState[i].view = nullptr;
        }
    }

    if (currentMouseState.view == view)
    {
        currentMouseState.view->interruptGestures(false);
        currentMouseState.view = nullptr;
    }

    // Null out dangling saved focus; keep the slot so push/pop stay paired per activity.
    for (View*& saved : focusStack)
    {
        if (saved == view)
            saved = nullptr;
    }
}

bool Application::loadFontFromFile(const std::string& fontName, const std::string& filePath)
{
    int handle = nvgCreateFont(Application::getNVGContext(), fontName.c_str(), filePath.c_str());

    if (handle == FONT_INVALID)
    {
        Logger::warning("Could not load the font \"{}\"", fontName);
        return false;
    }

    Application::fontStash[fontName] = handle;
    return true;
}

bool Application::loadFontFromMemory(const std::string& fontName, void* data, size_t size, bool freeData)
{
    int handle = nvgCreateFontMem(Application::getNVGContext(), fontName.c_str(), (unsigned char*) data, static_cast<int>(size), freeData);

    if (handle == FONT_INVALID)
    {
        Logger::warning("Could not load the font \"{}\"", fontName);
        return false;
    }

    Application::fontStash[fontName] = handle;
    return true;
}

void Application::crash(const std::string& text)
{
    // To be implemented
}

uint32_t Application::blockInputs(InputType type, bool muteSounds)
{
    uint32_t id = ++Application::blockInputsNextId;
    if (id == 0) // skip 0 on wraparound, it means "no handle"
        id = ++Application::blockInputsNextId;

    Application::muteSounds |= muteSounds;
    Application::blockInputsMask.push_back({ id, static_cast<uint8_t>(type) });

    getGlobalHintsUpdateEvent()->fire();
    return id;
}

void Application::unblockInputs(uint32_t handle)
{
    if (handle != 0)
    {
        auto it = std::find_if(
            Application::blockInputsMask.begin(),
            Application::blockInputsMask.end(),
            [handle](const InputBlockEntry& e) { return e.id == handle; }
        );
        if (it != Application::blockInputsMask.end())
            Application::blockInputsMask.erase(it);
    }

    if (Application::blockInputsMask.empty())
        Application::muteSounds = false;

    getGlobalHintsUpdateEvent()->fire();
}

void Application::unblockInputs()
{
    if (!Application::blockInputsMask.empty())
        Application::blockInputsMask.pop_back();

    if (Application::blockInputsMask.empty())
        Application::muteSounds = false;

    getGlobalHintsUpdateEvent()->fire();
}

bool Application::isInputBlocked(InputType type)
{
    if (Application::blockInputsMask.empty())
        return false;

    return ((Application::blockInputsMask.back().mask & static_cast<uint8_t>(type)) != 0);
}

bool Application::isInteractive() { return Application::interactive; }

void Application::setForegroundMode(bool mode) { Application::interactive = mode; }

void Application::setSwapInputKeys(bool swap)
{
    swapInputKeys = swap;
    getGlobalHintsUpdateEvent()->fire();
}

NVGcontext* Application::getNVGContext() { return Application::platform->getVideoContext()->getNVGContext(); }

void Application::setCommonFooter(const std::string& footer) { Application::commonFooter = footer; }

std::string* Application::getCommonFooter() { return &Application::commonFooter; }

void Application::setWindowSize(int width, int height)
{
    Application::windowWidth  = width;
    Application::windowHeight = height;

    // Rescale UI
    Application::windowScale   = (float) width / (float) ORIGINAL_WINDOW_WIDTH;
    Application::contentWidth  = ORIGINAL_WINDOW_WIDTH;
    Application::contentHeight = (unsigned) roundf((float) height / Application::windowScale);

    for (Activity* activity : Application::activitiesStack)
        activity->onWindowSizeChanged();

    brls::Application::setActiveEvent(true);
}

void Application::onWindowResized(int width, int height)
{
    // Trigger event when Window size is stable
    static size_t iter = 0;
    brls::cancelDelay(iter);
    iter = brls::delay(
        100,
        [width, height]()
        {
            Application::setWindowSize(width, height);
            Application::getWindowSizeChangedEvent()->fire();

            Logger::info(
                "Window size changed to {}x{}, content size: {}x{} windowScale: {}",
                width,
                height,
                contentWidth,
                contentHeight,
                Application::windowScale
            );

            brls::Logger::info("scale factor: {}", Application::getPlatform()->getVideoContext()->getScaleFactor());
        }
    );
}

void Application::setWindowPosition(int x, int y)
{
    Application::windowXPos = x;
    Application::windowYPos = y;
}

void Application::setWindowSafeArea(SafeAreaInsets safearea) { Application::windowSafeArea = safearea; }

void Application::onWindowSafeAreaChanged(SafeAreaInsets safearea)
{
    static size_t iter = 0;
    brls::cancelDelay(iter);
    iter = brls::delay(
        100,
        [safearea]()
        {
            Application::setWindowSafeArea(safearea);
            Application::getWindowSafeAreaChangedEvent()->fire(safearea);
        }
    );
}

void Application::onWindowReposition(int x, int y)
{
    static size_t iter = 0;
    brls::cancelDelay(iter);
    iter = brls::delay(
        500,
        [x, y]()
        {
            Logger::debug("Window position changed to {}x{}", x, y);
            Application::setWindowPosition(x, y);
        }
    );
}

std::string Application::getTitle() { return Application::title; }

GenericEvent* Application::getGlobalFocusChangeEvent() { return &Application::globalFocusChangeEvent; }

VoidEvent* Application::getGlobalHintsUpdateEvent() { return &Application::globalHintsUpdateEvent; }

Event<InputType>* Application::getGlobalInputTypeChangeEvent() { return &Application::globalInputTypeChangeEvent; }

VoidEvent* Application::getRunLoopEvent() { return &Application::runLoopEvent; }

VoidEvent* Application::getPostFrameEvent() { return &Application::postFrameEvent; }

VoidEvent* Application::getExitEvent() { return &Application::exitEvent; }

VoidEvent* Application::getExitDoneEvent() { return &Application::exitDoneEvent; }

VoidEvent* Application::getWindowSizeChangedEvent() { return &Application::windowSizeChangedEvent; }

Event<SafeAreaInsets>* Application::getWindowSafeAreaChangedEvent() { return &Application::windowSafeAreaChangeEvent; }

VoidEvent* Application::getWindowCreationDoneEvent() { return &Application::windowCreationDoneEvent; }

VoidEvent* Application::getWindowShouldCloseEvent() { return &Application::windowShouldCloseEvent; }

Event<bool>* Application::getWindowFocusChangedEvent() { return &Application::windowFocusChangedEvent; }

int Application::getFont(const std::string& fontName)
{
    if (Application::fontStash.count(fontName) == 0)
        return FONT_INVALID;

    return Application::fontStash[fontName];
}

int Application::getDefaultFont()
{
#ifdef __SWITCH__
    static int regular = Application::getFont(FONT_REGULAR);
#else
    static int regular = Application::getFont(FONT_REGULAR);
#endif
    return regular;
}

bool Application::XMLViewsRegisterContains(const std::string& name) { return Application::xmlViewsRegister.count(name) > 0; }

XMLViewCreator Application::getXMLViewCreator(const std::string& name) { return Application::xmlViewsRegister[name]; }

void Application::registerBuiltInXMLViews()
{
    Application::registerXMLView("brls:Box", Box::create);
    Application::registerXMLView("brls:Rectangle", Rectangle::create);
    Application::registerXMLView("brls:AppletFrame", AppletFrame::create);
    Application::registerXMLView("brls:Label", Label::create);
    Application::registerXMLView("brls:TabFrame", TabFrame::create);
    Application::registerXMLView("brls:Sidebar", Sidebar::create);
    Application::registerXMLView("brls:Header", Header::create);
    Application::registerXMLView("brls:ScrollingFrame", ScrollingFrame::create);
    Application::registerXMLView("brls:HScrollingFrame", HScrollingFrame::create);
    Application::registerXMLView("brls:RecyclerFrame", RecyclerFrame::create);
    Application::registerXMLView("brls:Image", Image::create);
    Application::registerXMLView("brls:Padding", Padding::create);
    Application::registerXMLView("brls:Button", Button::create);
    Application::registerXMLView("brls:CheckBox", CheckBox::create);
    Application::registerXMLView("brls:Hints", Hints::create);
    Application::registerXMLView("brls:Slider", Slider::create);
    Application::registerXMLView("brls:BottomBar", BottomBar::create);
    Application::registerXMLView("brls:ProgressSpinner", ProgressSpinner::create);

    // Cells
    Application::registerXMLView("brls:DetailCell", DetailCell::create);
    Application::registerXMLView("brls:RadioCell", RadioCell::create);
    Application::registerXMLView("brls:BooleanCell", BooleanCell::create);
    Application::registerXMLView("brls:SelectorCell", SelectorCell::create);
    Application::registerXMLView("brls:InputCell", InputCell::create);
    Application::registerXMLView("brls:InputNumericCell", InputNumericCell::create);
    Application::registerXMLView("brls:SliderCell", SliderCell::create);

    // Widgets
    Application::registerXMLView("brls:Account", AccountWidget::create);
    Application::registerXMLView("brls:Battery", BatteryWidget::create);
    Application::registerXMLView("brls:Wireless", WirelessWidget::create);
    Application::registerXMLView("brls:Gamepad", GamepadWidget::create);
}

void Application::registerXMLView(const std::string& name, XMLViewCreator creator)
{
    Application::xmlViewsRegister[name] = std::move(creator);
}

} // namespace brls
