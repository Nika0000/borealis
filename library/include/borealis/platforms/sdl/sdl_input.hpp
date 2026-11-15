#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <borealis/core/input.hpp>

namespace brls
{

// Input manager for SDL gamepad and keyboard
class SDLInputManager : public InputManager
{
  public:
    explicit SDLInputManager(SDL_Window* window);

    ~SDLInputManager() override;

    short getControllersConnectedCount() override;

    std::vector<ControllerInfo> getConnectedControllers() override;

    void updateUnifiedControllerState(ControllerState* state) override;

    void updateControllerState(ControllerState* state, int controller) override;

    bool getKeyboardKeyState(BrlsKeyboardScancode state) override;

    void updateTouchStates(std::vector<RawTouchState>* states) override;

    void updateMouseStates(RawMouseState* state) override;

    void sendRumble(unsigned short controller, unsigned short lowFreqMotor, unsigned short highFreqMotor) override;

    void sendRumble(unsigned short controller, unsigned short lowFreqMotor, unsigned short highFreqMotor, unsigned short leftTriggerFreqMotor, unsigned short rightTriggerFreqMotor) override;

    void runloopStart() override;

    void setPointerLock(bool lock) override;

    void setCursorType(CursorType type) override;

    void updateMouseMotion(SDL_MouseMotionEvent event);

    void updateMouseWheel(SDL_MouseWheelEvent event);

    void updateControllerSensorsUpdate(SDL_GamepadSensorEvent event);

    void updateKeyboardState(SDL_KeyboardEvent event);

    void clearInputState() override;

  private:
    Point scrollOffset;
    Point pointerOffset;
    Point pointerOffsetBuffer;
    bool pointerLocked = false;

    std::array<SDL_Cursor*, _CURSOR_MAX> cursors { };

    SDL_Window* window;
};

};
