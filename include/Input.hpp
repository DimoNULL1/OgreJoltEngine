#pragma once
#include <Windows.h>
#include <OgreVector2.h>

class InputManager {
private:
    POINT m_lastMousePos;
    bool m_cursorLocked = true;

public:
    InputManager() {
        GetCursorPos(&m_lastMousePos);
    }

    // Опрос
    Ogre::Vector2 updateMouse(HWND hwnd) {
        if (GetActiveWindow() != hwnd) return Ogre::Vector2::ZERO;

        Ogre::Vector2 mouseDelta = Ogre::Vector2::ZERO;
        if (m_cursorLocked) {
            POINT currentPos;
            GetCursorPos(&currentPos);
            mouseDelta.x = static_cast<float>(currentPos.x - m_lastMousePos.x);
            mouseDelta.y = static_cast<float>(currentPos.y - m_lastMousePos.y);
            SetCursorPos(m_lastMousePos.x, m_lastMousePos.y);
        }
        else {
            GetCursorPos(&m_lastMousePos);
        }
        return mouseDelta;
    }

    // Еще опрос
    bool isKeyDown(int keyVirtualCode) const {
        return (GetAsyncKeyState(keyVirtualCode) & 0x8000) != 0;
    }

    void setCursorLock(bool lock) {
        m_cursorLocked = lock;
        if (lock) {
            GetCursorPos(&m_lastMousePos);
            ShowCursor(FALSE);
        }
        else {
            ShowCursor(TRUE);
        }
    }

    bool isCursorLocked() const { return m_cursorLocked; }
};