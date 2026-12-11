/*
    Copyright 2021 natinusala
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

#include <borealis/core/application.hpp>
#include <borealis/core/ime.hpp>
#include <borealis/core/logger.hpp>
#include <borealis/platforms/sdl/sdl_input.hpp>

namespace brls
{

#if defined(PLATFORM_IOS)
extern void init_device_rumble();
extern void device_rumble(unsigned short lowFreqMotor, unsigned short highFreqMotor, unsigned int durationMs);
#else
void init_device_rumble() {}
void device_rumble(unsigned short lowFreqMotor, unsigned short highFreqMotor, unsigned int durationMs) {}
#endif

#define SDL_GAMEPAD_BUTTON_NONE SIZE_MAX
#define SDL_GAMEPAD_BUTTON_MAX 15
#define SDL_GAMEPAD_AXIS_MAX 6
#define SDL_STICKY 2
#define SDL_RELEASED 0
#define SDL_PRESSED 1

/// HidKeyboardScancode
/// Uses the same key codes as GLFW
static constexpr BrlsKeyboardScancode sdlToBrlsKeyboardScancode(SDL_Scancode scancode)
{
    if (scancode == SDL_SCANCODE_UNKNOWN)
        return BRLS_KBD_KEY_UNKNOWN;

    // 1 - 9
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9)
        return (BrlsKeyboardScancode) (BRLS_KBD_KEY_1 + static_cast<int>(scancode) - SDL_SCANCODE_1);

    // KP1 - KP9
    if (scancode >= SDL_SCANCODE_KP_1 && scancode <= SDL_SCANCODE_KP_9)
        return (BrlsKeyboardScancode) (BRLS_KBD_KEY_KP_1 + static_cast<int>(scancode) - SDL_SCANCODE_KP_1);

    // A - Z
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
        return (BrlsKeyboardScancode) (BRLS_KBD_KEY_A + static_cast<int>(scancode) - SDL_SCANCODE_A);

    // F1 - F12
    if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12)
        return (BrlsKeyboardScancode) (BRLS_KBD_KEY_F1 + static_cast<int>(scancode) - SDL_SCANCODE_F1);

    switch (scancode)
    {
        case SDL_SCANCODE_UNKNOWN:
            return BRLS_KBD_KEY_UNKNOWN;

            /* Printable keys */
        case SDL_SCANCODE_SPACE:
            return BRLS_KBD_KEY_SPACE;
        case SDL_SCANCODE_APOSTROPHE:
            return BRLS_KBD_KEY_APOSTROPHE;
        case SDL_SCANCODE_COMMA:
            return BRLS_KBD_KEY_COMMA;
        case SDL_SCANCODE_MINUS:
            return BRLS_KBD_KEY_MINUS;
        case SDL_SCANCODE_PERIOD:
            return BRLS_KBD_KEY_PERIOD;
        case SDL_SCANCODE_SLASH:
            return BRLS_KBD_KEY_SLASH;
        case SDL_SCANCODE_0:
            return BRLS_KBD_KEY_0;
        case SDL_SCANCODE_SEMICOLON:
            return BRLS_KBD_KEY_SEMICOLON;
        case SDL_SCANCODE_EQUALS:
            return BRLS_KBD_KEY_EQUAL;
        case SDL_SCANCODE_LEFTBRACKET:
            return BRLS_KBD_KEY_LEFT_BRACKET;
        case SDL_SCANCODE_BACKSLASH:
            return BRLS_KBD_KEY_BACKSLASH;
        case SDL_SCANCODE_RIGHTBRACKET:
            return BRLS_KBD_KEY_RIGHT_BRACKET;
        case SDL_SCANCODE_GRAVE:
            return BRLS_KBD_KEY_GRAVE_ACCENT;
        case SDL_SCANCODE_INTERNATIONAL1:
            return BRLS_KBD_KEY_WORLD_1;

            /* Function keys */
        case SDL_SCANCODE_ESCAPE:
            return BRLS_KBD_KEY_ESCAPE;
        case SDL_SCANCODE_RETURN:
            return BRLS_KBD_KEY_ENTER;
        case SDL_SCANCODE_TAB:
            return BRLS_KBD_KEY_TAB;
        case SDL_SCANCODE_BACKSPACE:
            return BRLS_KBD_KEY_BACKSPACE;
        case SDL_SCANCODE_INSERT:
            return BRLS_KBD_KEY_INSERT;
        case SDL_SCANCODE_DELETE:
            return BRLS_KBD_KEY_DELETE;
        case SDL_SCANCODE_RIGHT:
            return BRLS_KBD_KEY_RIGHT;
        case SDL_SCANCODE_LEFT:
            return BRLS_KBD_KEY_LEFT;
        case SDL_SCANCODE_DOWN:
            return BRLS_KBD_KEY_DOWN;
        case SDL_SCANCODE_UP:
            return BRLS_KBD_KEY_UP;
        case SDL_SCANCODE_PAGEUP:
            return BRLS_KBD_KEY_PAGE_UP;
        case SDL_SCANCODE_PAGEDOWN:
            return BRLS_KBD_KEY_PAGE_DOWN;
        case SDL_SCANCODE_HOME:
            return BRLS_KBD_KEY_HOME;
        case SDL_SCANCODE_END:
            return BRLS_KBD_KEY_END;
        case SDL_SCANCODE_CAPSLOCK:
            return BRLS_KBD_KEY_CAPS_LOCK;
        case SDL_SCANCODE_SCROLLLOCK:
            return BRLS_KBD_KEY_SCROLL_LOCK;
        case SDL_SCANCODE_NUMLOCKCLEAR:
            return BRLS_KBD_KEY_NUM_LOCK;
        case SDL_SCANCODE_PRINTSCREEN:
            return BRLS_KBD_KEY_PRINT_SCREEN;
        case SDL_SCANCODE_PAUSE:
            return BRLS_KBD_KEY_PAUSE;
        case SDL_SCANCODE_KP_0:
            return BRLS_KBD_KEY_KP_0;
        case SDL_SCANCODE_KP_DECIMAL:
            return BRLS_KBD_KEY_KP_DECIMAL;
        case SDL_SCANCODE_KP_DIVIDE:
            return BRLS_KBD_KEY_KP_DIVIDE;
        case SDL_SCANCODE_KP_MULTIPLY:
            return BRLS_KBD_KEY_KP_MULTIPLY;
        case SDL_SCANCODE_KP_MINUS:
            return BRLS_KBD_KEY_KP_SUBTRACT;
        case SDL_SCANCODE_KP_PLUS:
            return BRLS_KBD_KEY_KP_ADD;
        case SDL_SCANCODE_KP_ENTER:
            return BRLS_KBD_KEY_KP_ENTER;
        case SDL_SCANCODE_KP_EQUALS:
            return BRLS_KBD_KEY_KP_EQUAL;
        case SDL_SCANCODE_LSHIFT:
            return BRLS_KBD_KEY_LEFT_SHIFT;
        case SDL_SCANCODE_LCTRL:
            return BRLS_KBD_KEY_LEFT_CONTROL;
        case SDL_SCANCODE_LALT:
            return BRLS_KBD_KEY_LEFT_ALT;
        case SDL_SCANCODE_LGUI:
            return BRLS_KBD_KEY_LEFT_SUPER;
        case SDL_SCANCODE_RSHIFT:
            return BRLS_KBD_KEY_RIGHT_SHIFT;
        case SDL_SCANCODE_RCTRL:
            return BRLS_KBD_KEY_RIGHT_CONTROL;
        case SDL_SCANCODE_RALT:
            return BRLS_KBD_KEY_RIGHT_ALT;
        case SDL_SCANCODE_RGUI:
            return BRLS_KBD_KEY_RIGHT_SUPER;
        case SDL_SCANCODE_MENU:
            return BRLS_KBD_KEY_MENU;
        default:
            return BRLS_KBD_KEY_UNKNOWN;
    }
}

static constexpr SDL_Scancode brlsToSdlKeyboardScancode(BrlsKeyboardScancode scancode)
{
    if (scancode == BRLS_KBD_KEY_UNKNOWN)
        return SDL_SCANCODE_UNKNOWN;

    // 1 - 9
    if (scancode >= BRLS_KBD_KEY_1 && scancode <= BRLS_KBD_KEY_9)
        return (SDL_Scancode) (SDL_SCANCODE_1 + static_cast<int>(scancode) - BRLS_KBD_KEY_1);

    // KP1 - KP9
    if (scancode >= BRLS_KBD_KEY_KP_1 && scancode <= BRLS_KBD_KEY_KP_9)
        return (SDL_Scancode) (SDL_SCANCODE_KP_1 + static_cast<int>(scancode) - BRLS_KBD_KEY_KP_1);

    // A - Z
    if (scancode >= BRLS_KBD_KEY_A && scancode <= BRLS_KBD_KEY_Z)
        return (SDL_Scancode) (SDL_SCANCODE_A + static_cast<int>(scancode) - BRLS_KBD_KEY_A);

    // F1 - F12
    if (scancode >= BRLS_KBD_KEY_F1 && scancode <= BRLS_KBD_KEY_F12)
        return (SDL_Scancode) (SDL_SCANCODE_F1 + static_cast<int>(scancode) - BRLS_KBD_KEY_F1);

    switch (scancode)
    {
        case BRLS_KBD_KEY_UNKNOWN:
            return SDL_SCANCODE_UNKNOWN;

            /* Printable keys */
        case BRLS_KBD_KEY_SPACE:
            return SDL_SCANCODE_SPACE;
        case BRLS_KBD_KEY_APOSTROPHE:
            return SDL_SCANCODE_APOSTROPHE;
        case BRLS_KBD_KEY_COMMA:
            return SDL_SCANCODE_COMMA;
        case BRLS_KBD_KEY_MINUS:
            return SDL_SCANCODE_MINUS;
        case BRLS_KBD_KEY_PERIOD:
            return SDL_SCANCODE_PERIOD;
        case BRLS_KBD_KEY_SLASH:
            return SDL_SCANCODE_SLASH;
        case BRLS_KBD_KEY_0:
            return SDL_SCANCODE_0;
        case BRLS_KBD_KEY_SEMICOLON:
            return SDL_SCANCODE_SEMICOLON;
        case BRLS_KBD_KEY_EQUAL:
            return SDL_SCANCODE_EQUALS;
        case BRLS_KBD_KEY_LEFT_BRACKET:
            return SDL_SCANCODE_LEFTBRACKET;
        case BRLS_KBD_KEY_BACKSLASH:
            return SDL_SCANCODE_BACKSLASH;
        case BRLS_KBD_KEY_RIGHT_BRACKET:
            return SDL_SCANCODE_RIGHTBRACKET;
        case BRLS_KBD_KEY_GRAVE_ACCENT:
            return SDL_SCANCODE_GRAVE;
        case BRLS_KBD_KEY_WORLD_1:
            return SDL_SCANCODE_INTERNATIONAL1;

            /* Function keys */
        case BRLS_KBD_KEY_ESCAPE:
            return SDL_SCANCODE_ESCAPE;
        case BRLS_KBD_KEY_ENTER:
            return SDL_SCANCODE_RETURN;
        case BRLS_KBD_KEY_TAB:
            return SDL_SCANCODE_TAB;
        case BRLS_KBD_KEY_BACKSPACE:
            return SDL_SCANCODE_BACKSPACE;
        case BRLS_KBD_KEY_INSERT:
            return SDL_SCANCODE_INSERT;
        case BRLS_KBD_KEY_DELETE:
            return SDL_SCANCODE_DELETE;
        case BRLS_KBD_KEY_RIGHT:
            return SDL_SCANCODE_RIGHT;
        case BRLS_KBD_KEY_LEFT:
            return SDL_SCANCODE_LEFT;
        case BRLS_KBD_KEY_DOWN:
            return SDL_SCANCODE_DOWN;
        case BRLS_KBD_KEY_UP:
            return SDL_SCANCODE_UP;
        case BRLS_KBD_KEY_PAGE_UP:
            return SDL_SCANCODE_PAGEUP;
        case BRLS_KBD_KEY_PAGE_DOWN:
            return SDL_SCANCODE_PAGEDOWN;
        case BRLS_KBD_KEY_HOME:
            return SDL_SCANCODE_HOME;
        case BRLS_KBD_KEY_END:
            return SDL_SCANCODE_END;
        case BRLS_KBD_KEY_CAPS_LOCK:
            return SDL_SCANCODE_CAPSLOCK;
        case BRLS_KBD_KEY_SCROLL_LOCK:
            return SDL_SCANCODE_SCROLLLOCK;
        case BRLS_KBD_KEY_NUM_LOCK:
            return SDL_SCANCODE_NUMLOCKCLEAR;
        case BRLS_KBD_KEY_PRINT_SCREEN:
            return SDL_SCANCODE_PRINTSCREEN;
        case BRLS_KBD_KEY_PAUSE:
            return SDL_SCANCODE_PAUSE;
        case BRLS_KBD_KEY_KP_0:
            return SDL_SCANCODE_KP_0;
        case BRLS_KBD_KEY_KP_DECIMAL:
            return SDL_SCANCODE_KP_DECIMAL;
        case BRLS_KBD_KEY_KP_DIVIDE:
            return SDL_SCANCODE_KP_DIVIDE;
        case BRLS_KBD_KEY_KP_MULTIPLY:
            return SDL_SCANCODE_KP_MULTIPLY;
        case BRLS_KBD_KEY_KP_SUBTRACT:
            return SDL_SCANCODE_KP_MINUS;
        case BRLS_KBD_KEY_KP_ADD:
            return SDL_SCANCODE_KP_PLUS;
        case BRLS_KBD_KEY_KP_ENTER:
            return SDL_SCANCODE_KP_ENTER;
        case BRLS_KBD_KEY_KP_EQUAL:
            return SDL_SCANCODE_KP_EQUALS;
        case BRLS_KBD_KEY_LEFT_SHIFT:
            return SDL_SCANCODE_LSHIFT;
        case BRLS_KBD_KEY_LEFT_CONTROL:
            return SDL_SCANCODE_LCTRL;
        case BRLS_KBD_KEY_LEFT_ALT:
            return SDL_SCANCODE_LALT;
        case BRLS_KBD_KEY_LEFT_SUPER:
            return SDL_SCANCODE_LGUI;
        case BRLS_KBD_KEY_RIGHT_SHIFT:
            return SDL_SCANCODE_RSHIFT;
        case BRLS_KBD_KEY_RIGHT_CONTROL:
            return SDL_SCANCODE_RCTRL;
        case BRLS_KBD_KEY_RIGHT_ALT:
            return SDL_SCANCODE_RALT;
        case BRLS_KBD_KEY_RIGHT_SUPER:
            return SDL_SCANCODE_RGUI;
        case BRLS_KBD_KEY_MENU:
            return SDL_SCANCODE_MENU;
        default:
            return SDL_SCANCODE_UNKNOWN;
    }
}

// LT and RT do not exist here because they are axes
static const size_t SDL_BUTTONS_MAPPING[SDL_GAMEPAD_BUTTON_MAX] = {
    BUTTON_A,     // SDL_CONTROLLER_BUTTON_A
    BUTTON_B,     // SDL_CONTROLLER_BUTTON_B
    BUTTON_X,     // SDL_CONTROLLER_BUTTON_X
    BUTTON_Y,     // SDL_CONTROLLER_BUTTON_Y
    BUTTON_BACK,  // SDL_CONTROLLER_BUTTON_BACK
    BUTTON_GUIDE, // SDL_CONTROLLER_BUTTON_GUIDE
    BUTTON_START, // SDL_CONTROLLER_BUTTON_START
    BUTTON_LSB,   //    SDL_CONTROLLER_BUTTON_LEFTSTICK
    BUTTON_RSB,   //    SDL_CONTROLLER_BUTTON_RIGHTSTICK
    BUTTON_LB,    //    SDL_CONTROLLER_BUTTON_LEFTSHOULDER
    BUTTON_RB,    //    SDL_CONTROLLER_BUTTON_RIGHTSHOULDER
    BUTTON_UP,    //    SDL_CONTROLLER_BUTTON_DPAD_UP
    BUTTON_DOWN,  //    SDL_CONTROLLER_BUTTON_DPAD_DOWN
    BUTTON_LEFT,  //    SDL_CONTROLLER_BUTTON_DPAD_LEFT
    BUTTON_RIGHT, //    SDL_CONTROLLER_BUTTON_DPAD_RIGHT
};

static const size_t SDL_GAMEPAD_TO_KEYBOARD[SDL_GAMEPAD_BUTTON_MAX] = {
    SDL_SCANCODE_RETURN,  // SDL_CONTROLLER_BUTTON_A
    SDL_SCANCODE_ESCAPE,  // SDL_CONTROLLER_BUTTON_B
    SDL_SCANCODE_X,       // SDL_CONTROLLER_BUTTON_X
    SDL_SCANCODE_Y,       // SDL_CONTROLLER_BUTTON_Y
    SDL_SCANCODE_F1,      // SDL_CONTROLLER_BUTTON_BACK
    SDL_SCANCODE_UNKNOWN, // SDL_CONTROLLER_BUTTON_GUIDE
    SDL_SCANCODE_F2,      // SDL_CONTROLLER_BUTTON_START
    SDL_SCANCODE_Q,       // SDL_CONTROLLER_BUTTON_LEFTSTICK
    SDL_SCANCODE_P,       // SDL_CONTROLLER_BUTTON_RIGHTSTICK
    SDL_SCANCODE_L,       // SDL_CONTROLLER_BUTTON_LEFTSHOULDER
    SDL_SCANCODE_R,       // SDL_CONTROLLER_BUTTON_RIGHTSHOULDER
    SDL_SCANCODE_UP,      // SDL_CONTROLLER_BUTTON_DPAD_UP
    SDL_SCANCODE_DOWN,    // SDL_CONTROLLER_BUTTON_DPAD_DOWN
    SDL_SCANCODE_LEFT,    // SDL_CONTROLLER_BUTTON_DPAD_LEFT
    SDL_SCANCODE_RIGHT,   // SDL_CONTROLLER_BUTTON_DPAD_RIGHT
};

static const ControllerType SDL_GAMEPAD_TYPE_MAPPING[SDL_GAMEPAD_TYPE_COUNT] = {
    ControllerType::UNKNOWN,                      // SDL_GAMEPAD_TYPE_UNKNOWN
    ControllerType::STANDARD,                     // SDL_GAMEPAD_TYPE_STANDARD
    ControllerType::XBOX360,                      // SDL_GAMEPAD_TYPE_XBOX360
    ControllerType::XBOXONE,                      // SDL_GAMEPAD_TYPE_XBOXONE
    ControllerType::PS3,                          // SDL_GAMEPAD_TYPE_PS3
    ControllerType::PS4,                          // SDL_GAMEPAD_TYPE_PS4
    ControllerType::PS5,                          // SDL_GAMEPAD_TYPE_PS5
    ControllerType::NINTENDO_SWITCH_PRO,          // SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO
    ControllerType::NINTENDO_SWITCH_JOYCON_LEFT,  // SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT
    ControllerType::NINTENDO_SWITCH_JOYCON_RIGHT, // SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT
    ControllerType::NINTENDO_SWITCH_JOYCON_PAIR,  // SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR
    ControllerType::GAMECUBE,                     // SDL_GAMEPAD_TYPE_GAMECUBE
};

static ControllerFeatures sdlGetControllerFeatures(SDL_Gamepad* gamepad)
{
    ControllerFeatures features = ControllerFeatures::NONE;
    SDL_PropertiesID props      = SDL_GetGamepadProperties(gamepad);

    if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false))
        features |= ControllerFeatures::RUMBLE;
    if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_TRIGGER_RUMBLE_BOOLEAN, false))
        features |= ControllerFeatures::TRIGGER_RUMBLE;
    if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_MONO_LED_BOOLEAN, false))
        features |= ControllerFeatures::MONO_LED;
    if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false))
        features |= ControllerFeatures::RGB_LED;
    if (SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_PLAYER_LED_BOOLEAN, false))
        features |= ControllerFeatures::PLAYER_LED;
    if (SDL_GamepadHasSensor(gamepad, SDL_SENSOR_GYRO))
        features |= ControllerFeatures::GYRO;
    if (SDL_GamepadHasSensor(gamepad, SDL_SENSOR_ACCEL))
        features |= ControllerFeatures::ACCEL;
    if (SDL_GetNumGamepadTouchpads(gamepad) > 0)
        features |= ControllerFeatures::TOUCHPAD;

    int percent                 = 0;
    SDL_PowerState batteryState = SDL_GetGamepadPowerInfo(gamepad, &percent);
    if (batteryState != SDL_POWERSTATE_UNKNOWN && batteryState != SDL_POWERSTATE_NO_BATTERY)
        features |= ControllerFeatures::BATTERY;

    return features;
}

static std::unordered_map<SDL_Scancode, int> keyboardKeys {};

static const size_t SDL_AXIS_MAPPING[SDL_GAMEPAD_AXIS_MAX] = {
    LEFT_X, LEFT_Y, RIGHT_X, RIGHT_Y, LEFT_Z, RIGHT_Z,
};

std::vector<std::pair<size_t, std::pair<SDL_JoystickID, SDL_Gamepad*>>> controllers;

static int mouseButtons[3] = { 0 };

static inline int getMouseButtonState(int buttonIndex)
{
    if (mouseButtons[buttonIndex - 1] == SDL_STICKY)
    {
        mouseButtons[buttonIndex - 1] = SDL_RELEASED;
        return SDL_PRESSED;
    }
    else
    {
        return mouseButtons[buttonIndex - 1];
    }
}

static inline bool getKeyboardKeys(SDL_Scancode code)
{
    if (keyboardKeys.find(code) == keyboardKeys.end())
        return SDL_RELEASED;
    // Using SDL_STICKY to ensure that no input is lost
    // It's very helpful for devices with frame drops such as PSV
    if (keyboardKeys[code] == SDL_STICKY)
    {
        keyboardKeys[code] = SDL_RELEASED;
        return SDL_PRESSED;
    }
    else
    {
        return keyboardKeys[code];
    }
}

static ControllerType sdlControllerTypeToBrls(SDL_GamepadType t)
{
    if (t >= 0 && t < SDL_GAMEPAD_TYPE_COUNT)
        return SDL_GAMEPAD_TYPE_MAPPING[t];
    return ControllerType::UNKNOWN;
}

static bool sdlEventWatcher(void* data, SDL_Event* event)
{
    if (event->type == SDL_EVENT_GAMEPAD_ADDED)
    {
        SDL_Gamepad* controller = SDL_OpenGamepad(event->gdevice.which);
        if (controller)
        {
            SDL_Joystick* joystick = SDL_GetGamepadJoystick(controller);
            SDL_JoystickID jid     = SDL_GetJoystickID(joystick);

            auto it = std::find_if(controllers.begin(), controllers.end(), [jid](const auto& c) { return c.second.first == jid; });

            if (it == controllers.end())
            {
                size_t index = controllers.size();
                controllers.push_back({ index, { jid, controller } });
                ControllerType brlsType = sdlControllerTypeToBrls(SDL_GetGamepadType(controller));
                Application::getPlatform()->getInputManager()->getControllerConnectionEvent()->fire(
                    ControllerInfo {
                        .index    = (uint32_t) index,
                        .type     = brlsType,
                        .features = sdlGetControllerFeatures(controller),
                        .state    = ControllerConnectionState::CONNECTED,
                    }
                );
            }
            else
            {
                SDL_CloseGamepad(it->second.second); // Close old one
                it->second.second = controller;
            }
        }
    }
    else if (event->type == SDL_EVENT_GAMEPAD_REMOVED)
    {
        for (auto it = controllers.begin(); it != controllers.end(); ++it)
        {
            if (it->second.first == event->gdevice.which)
            {
                ControllerType brlsType     = sdlControllerTypeToBrls(SDL_GetGamepadType(it->second.second));
                ControllerFeatures features = sdlGetControllerFeatures(it->second.second);
                size_t index                = it->first;
                SDL_CloseGamepad(it->second.second);
                controllers.erase(it);
                Application::getPlatform()->getInputManager()->getControllerConnectionEvent()->fire(
                    ControllerInfo {
                        .index    = (uint32_t) index,
                        .type     = brlsType,
                        .features = features,
                        .state    = ControllerConnectionState::DISCONNECTED,
                    }
                );
                break;
            }
        }

        Logger::info("Controller with id {} disconnected.", event->gdevice.which);
    }
    else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
    {
        if (event->button.button <= 3)
            mouseButtons[event->button.button - 1] = SDL_PRESSED;
    }
    else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP)
    {
        if (event->button.button <= 3)
            mouseButtons[event->button.button - 1] = SDL_STICKY;
    }
    else if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP)
    {
        keyboardKeys[event->key.scancode] = event->type == SDL_EVENT_KEY_DOWN ? SDL_PRESSED : SDL_STICKY;
    }
    Application::setActiveEvent(true);
    return true;
}

SDLInputManager::SDLInputManager(SDL_Window* window) : window(window)
{
    SDL_SetHint(SDL_HINT_TV_REMOTE_AS_JOYSTICK, "0");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MAC_CTRL_CLICK_EMULATE_RIGHT_CLICK, "1");
    SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");

    int32_t flags = SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD;
#ifndef __WINRT__
    flags |= SDL_INIT_HAPTIC;
#endif
    if (!SDL_Init(flags))
    {
        brls::fatal("Couldn't initialize joystick: " + std::string(SDL_GetError()));
    }

#ifdef USE_LIBROMFS
    if (GAMEPAD_DB.starts_with("@res/"))
    {
        try
        {
            const auto& db = romfs::get(GAMEPAD_DB.substr(5));

            if (!db.valid())
                throw std::runtime_error("Database not found or invalid");

            SDL_IOStream* rawDb = SDL_IOFromMem(const_cast<void*>(static_cast<const void*>(db.data())), db.size());

            if (!rawDb || SDL_AddGamepadMappingsFromIO(rawDb, true) == -1)
                throw std::runtime_error("SDL failed to load mappings");
        }
        catch (const std::exception& e)
        {
            Logger::warning("SDL: Input: Unable to load gamepad mappings from resource: {}", GAMEPAD_DB);
        }
    }
#else
    if (SDL_AddGamepadMappingsFromFile(GAMEPAD_DB.c_str()) == -1)
    {
        Logger::warning("SDL: Input: Unable to load gamepad mappings from file path: {}.", GAMEPAD_DB);
    }
#endif

    if (SDL_HasGamepad())
    {
        int numGamepads;
        SDL_JoystickID* joysticks = SDL_GetGamepads(&numGamepads);
        Logger::debug("Detected {} game controllers.", numGamepads);

        for (int i = 0; i < numGamepads; i++)
        {
            if (SDL_IsGamepad(joysticks[i]))
            {
                SDL_JoystickID jid   = joysticks[i];
                SDL_Gamepad* gamepad = SDL_OpenGamepad(jid);
                controllers.push_back({ controllers.size(), { jid, gamepad } });
            }
        }
    }

    SDL_AddEventWatch(sdlEventWatcher, this->window);

    Application::getRunLoopEvent()->subscribe(
        [this]()
        {
            if (fabs(scrollOffset.y) < 1)
                scrollOffset.y = 0;
            else
                scrollOffset.y *= 0.8;
            if (fabs(scrollOffset.x) < 1)
                scrollOffset.x = 0;
            else
                scrollOffset.x *= 0.8;

            pointerOffset.x = 0;
            pointerOffset.y = 0;
        }
    );

    init_device_rumble();
}

SDLInputManager::~SDLInputManager()
{
    SDL_SetCursor(SDL_GetDefaultCursor());
    for (SDL_Cursor* cursor : cursors)
    {
        if (cursor)
            SDL_DestroyCursor(cursor);
    }

    for (auto i : controllers)
    {
        SDL_CloseGamepad(i.second.second);
    }
}

short SDLInputManager::getControllersConnectedCount() { return controllers.size(); }

std::vector<ControllerInfo> SDLInputManager::getConnectedControllers()
{
    std::vector<ControllerInfo> result;
    result.reserve(controllers.size());
    for (const auto& c : controllers)
    {
        SDL_Gamepad* gamepad    = c.second.second;
        ControllerType brlsType = sdlControllerTypeToBrls(SDL_GetGamepadType(gamepad));
        result.push_back(
            ControllerInfo {
                .index    = (uint32_t) c.first,
                .type     = brlsType,
                .features = sdlGetControllerFeatures(gamepad),
                .state    = ControllerConnectionState::CONNECTED,
            }
        );
    }
    return result;
}

void SDLInputManager::updateUnifiedControllerState(ControllerState* state)
{
    for (bool& button : state->buttons)
        button = false;

    for (float& axe : state->axes)
        axe = 0;

    for (auto& c : controllers)
    {
        ControllerState localState {};
        updateControllerState(&localState, static_cast<int>(c.first));

        for (size_t i = 0; i < _BUTTON_MAX; i++)
            state->buttons[i] |= localState.buttons[i];

        for (size_t i = 0; i < _AXES_MAX; i++)
        {
            state->axes[i] += localState.axes[i];

            if (state->axes[i] < -1)
                state->axes[i] = -1;
            else if (state->axes[i] > 1)
                state->axes[i] = 1;
        }
    }

    // Add keyboard keys on top of gamepad buttons, except while inline text input owns the keyboard
    // (arrows and letters are text/caret input there, not navigation or actions)
    ImeManager* ime           = Application::getImeManager();
    const bool keyboardIsText = ime && ime->isInlineTextActive();
    for (size_t i = 2; i < SDL_GAMEPAD_BUTTON_MAX && !keyboardIsText; i++)
    {
        size_t brlsButton = SDL_BUTTONS_MAPPING[i];
        size_t key        = SDL_GAMEPAD_TO_KEYBOARD[i];
        if (key != SDL_SCANCODE_UNKNOWN)
            state->buttons[brlsButton] |= getKeyboardKeys((SDL_Scancode) key);
    }
    if (Application::isSwapInputKeys())
    {
        state->buttons[BUTTON_B] |= getKeyboardKeys(SDL_SCANCODE_KP_ENTER);
        state->buttons[BUTTON_B] |= getKeyboardKeys(SDL_SCANCODE_RETURN);
        state->buttons[BUTTON_A] |= getKeyboardKeys(SDL_SCANCODE_ESCAPE);
        state->buttons[BUTTON_A] |= getKeyboardKeys(SDL_SCANCODE_AC_BACK);
    }
    else
    {
        state->buttons[BUTTON_A] |= getKeyboardKeys(SDL_SCANCODE_KP_ENTER);
        state->buttons[BUTTON_A] |= getKeyboardKeys(SDL_SCANCODE_RETURN);
        state->buttons[BUTTON_B] |= getKeyboardKeys(SDL_SCANCODE_ESCAPE);
        state->buttons[BUTTON_B] |= getKeyboardKeys(SDL_SCANCODE_AC_BACK);
    }

    // Android tv remote control
    state->buttons[BUTTON_X] |= getKeyboardKeys(SDL_SCANCODE_MENU);

    state->buttons[BUTTON_NAV_UP] |= state->buttons[BUTTON_UP];
    state->buttons[BUTTON_NAV_RIGHT] |= state->buttons[BUTTON_RIGHT];
    state->buttons[BUTTON_NAV_DOWN] |= state->buttons[BUTTON_DOWN];
    state->buttons[BUTTON_NAV_LEFT] |= state->buttons[BUTTON_LEFT];
}

void SDLInputManager::updateControllerState(ControllerState* state, int controller)
{
    if (controllers.size() <= (size_t) controller)
        return;

    SDL_Gamepad* c = controllers[controller].second.second;

    for (size_t i = 0; i < SDL_GAMEPAD_BUTTON_MAX; i++)
    {
        // Translate SDL gamepad to borealis controller
        size_t brlsButton          = SDL_BUTTONS_MAPPING[i];
        state->buttons[brlsButton] = (bool) SDL_GetGamepadButton(c, (SDL_GamepadButton) i);
    }

    state->buttons[BUTTON_LT] = SDL_GetGamepadAxis(c, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 3276.7f;
    state->buttons[BUTTON_RT] = SDL_GetGamepadAxis(c, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 3276.7f;

    state->buttons[BUTTON_NAV_UP]    = SDL_GetGamepadAxis(c, SDL_GAMEPAD_AXIS_LEFTY) < -16383.5f || state->buttons[BUTTON_UP];
    state->buttons[BUTTON_NAV_RIGHT] = SDL_GetGamepadAxis(c, SDL_GAMEPAD_AXIS_LEFTX) > 16383.5f || state->buttons[BUTTON_RIGHT];
    state->buttons[BUTTON_NAV_DOWN]  = SDL_GetGamepadAxis(c, SDL_GAMEPAD_AXIS_LEFTY) > 16383.5f || state->buttons[BUTTON_DOWN];
    state->buttons[BUTTON_NAV_LEFT]  = SDL_GetGamepadAxis(c, SDL_GAMEPAD_AXIS_LEFTX) < -16383.5f || state->buttons[BUTTON_LEFT];

    for (size_t i = 0; i < SDL_GAMEPAD_AXIS_MAX; i++)
    {
        state->axes[SDL_AXIS_MAPPING[i]] = SDL_GetGamepadAxis(c, (SDL_GamepadAxis) i) / 32768.0;
    }
}

bool SDLInputManager::getKeyboardKeyState(BrlsKeyboardScancode state) { return getKeyboardKeys(brlsToSdlKeyboardScancode(state)); }

void SDLInputManager::clearInputState()
{
    keyboardKeys.clear();
    mouseButtons[0] = SDL_RELEASED;
    mouseButtons[1] = SDL_RELEASED;
    mouseButtons[2] = SDL_RELEASED;
}

void SDLInputManager::updateTouchStates(std::vector<RawTouchState>* states)
{
    int numTouchDevices;
    SDL_TouchID* devices = SDL_GetTouchDevices(&numTouchDevices);
    if (!devices)
        return;
    if (numTouchDevices == 0)
    {
        SDL_free(devices);
        return;
    }

    for (int deviceID = 0; deviceID < numTouchDevices; deviceID++)
    {
        SDL_TouchID device = devices[deviceID];
        int numTouchesCount;
        SDL_Finger** fingers = SDL_GetTouchFingers(device, &numTouchesCount);
        for (int touchID = 0; touchID < numTouchesCount; touchID++)
        {
            SDL_Finger* finger = fingers[touchID];

            RawTouchState state;
            state.pressed    = true;
            state.fingerId   = (int) finger->id;
            state.position.x = Application::contentWidth * finger->x;
            state.position.y = Application::contentHeight * finger->y;
            states->push_back(state);
        }
        SDL_free(fingers);
    }
    SDL_free(devices);
}

void SDLInputManager::updateMouseStates(RawMouseState* state)
{
    float x, y;
    SDL_GetMouseState(&x, &y);

    state->leftButton   = getMouseButtonState(SDL_BUTTON_LEFT);
    state->middleButton = getMouseButtonState(SDL_BUTTON_MIDDLE);
    state->rightButton  = getMouseButtonState(SDL_BUTTON_RIGHT);

#if defined(BOREALIS_USE_D3D11) || defined(BOREALIS_USE_METAL)
    // d3d11 scaleFactor 不计算在点击事件里
    state->position.x = x / Application::windowScale;
    state->position.y = y / Application::windowScale;
#else
    double scaleFactor = brls::Application::getPlatform()->getVideoContext()->getScaleFactor();
    state->position.x  = x * scaleFactor / Application::windowScale;
    state->position.y  = y * scaleFactor / Application::windowScale;
#endif

    state->offset = pointerOffset;
    state->scroll = scrollOffset;
}

void SDLInputManager::setPointerLock(bool lock)
{
    pointerLocked = lock;
    lock ? SDL_HideCursor() : SDL_ShowCursor();

    SDL_SetWindowRelativeMouseMode(window, lock);
}

void SDLInputManager::setCursorType(CursorType type)
{
    if (type < CURSOR_DEFAULT || type >= _CURSOR_MAX)
        return;

    SDL_Cursor*& cursor = cursors[type];
    if (!cursor)
        cursor = SDL_CreateSystemCursor(static_cast<SDL_SystemCursor>(type));

    if (cursor && SDL_GetCursor() != cursor)
        SDL_SetCursor(cursor);
}

void SDLInputManager::runloopStart()
{
    pointerOffset         = pointerOffsetBuffer;
    pointerOffsetBuffer.x = 0;
    pointerOffsetBuffer.y = 0;
}

void SDLInputManager::sendRumble(unsigned short controller, unsigned short lowFreqMotor, unsigned short highFreqMotor)
{
    if (controllers.size() <= controller)
    {
        device_rumble(lowFreqMotor, highFreqMotor, 30000);
        return;
    }

    SDL_Gamepad* c = controllers[controller].second.second;

    auto cProps    = SDL_GetGamepadProperties(c);
    bool hasRumble = SDL_GetBooleanProperty(cProps, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);

    if (!hasRumble)
    {
        device_rumble(lowFreqMotor, highFreqMotor, 30000);
        return;
    }

    SDL_RumbleGamepad(c, lowFreqMotor, highFreqMotor, 30000);
}

void SDLInputManager::sendRumble(
    unsigned short controller,
    unsigned short lowFreqMotor,
    unsigned short highFreqMotor,
    unsigned short leftTriggerFreqMotor,
    unsigned short rightTriggerFreqMotor
)
{
    if (controllers.size() <= controller)
    {
        device_rumble(lowFreqMotor, highFreqMotor, 30000);
        return;
    }

    SDL_Gamepad* c = controllers[controller].second.second;

    auto cProps    = SDL_GetGamepadProperties(c);
    bool hasRumble = SDL_GetBooleanProperty(cProps, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);

    if (!hasRumble)
    {
        device_rumble(lowFreqMotor, highFreqMotor, 30000);
        return;
    }

    SDL_RumbleGamepad(c, lowFreqMotor, highFreqMotor, 30000);
    SDL_RumbleGamepadTriggers(c, leftTriggerFreqMotor, rightTriggerFreqMotor, 30000);
}

void SDLInputManager::updateMouseMotion(SDL_MouseMotionEvent event)
{
    if (pointerLocked && !SDL_CursorVisible())
    {
        getMouseCusorOffsetChanged()->fire(Point(float(event.xrel), float(event.yrel)));

        int width, height;
        SDL_GetWindowSize(window, &width, &height);
        SDL_WarpMouseInWindow(window, static_cast<float>(width) / 2, static_cast<float>(height) / 2);
    }
}

void SDLInputManager::updateMouseWheel(SDL_MouseWheelEvent event)
{

    if (event.x == 0.0f && event.y == 0.0f)
        return;

#if defined(_WIN32) || defined(__linux__)
    this->scrollOffset.x += event.x * 30;
    this->scrollOffset.y += event.y * 30;
#else
    this->scrollOffset.x += event.x * 10;
    this->scrollOffset.y += event.y * 10;
#endif

    this->getMouseScrollOffsetChanged()->fire(Point(event.x, event.y));
}

void SDLInputManager::updateControllerSensorsUpdate(SDL_GamepadSensorEvent event)
{
    auto id = event.which;
    SensorEvent state;

    switch (event.sensor)
    {
        case SDL_SENSOR_ACCEL:
            state = SensorEvent { id, SensorEventType::ACCEL, { event.data[0], event.data[1], event.data[2] }, event.timestamp };
            getControllerSensorStateChanged()->fire(state);
            Application::setActiveEvent(true);
            break;
        case SDL_SENSOR_GYRO:
            state = SensorEvent { id, SensorEventType::GYRO, { event.data[0], event.data[1], event.data[2] }, event.timestamp };
            getControllerSensorStateChanged()->fire(state);
            Application::setActiveEvent(true);
            break;
    }
}

void SDLInputManager::updateKeyboardState(SDL_KeyboardEvent event)
{
    auto* self = (SDLInputManager*) Application::getPlatform()->getInputManager();
    KeyState state {};
    state.key     = sdlToBrlsKeyboardScancode(event.scancode);
    state.pressed = event.type == SDL_EVENT_KEY_DOWN;
    state.mods |= event.mod & SDL_KMOD_SHIFT ? BRLS_KBD_MODIFIER_SHIFT : 0;
    state.mods |= event.mod & SDL_KMOD_CTRL ? BRLS_KBD_MODIFIER_CTRL : 0;
    state.mods |= event.mod & SDL_KMOD_ALT ? BRLS_KBD_MODIFIER_ALT : 0;
    state.mods |= event.mod & SDL_KMOD_GUI ? BRLS_KBD_MODIFIER_META : 0;

    self->getKeyboardKeyStateChanged()->fire(state);
    Application::setActiveEvent(true);
}

};
