#pragma once

#include <Windows.h>
#include <iostream>
#include <vector>

#include "Init.hpp"
#include "Physics.hpp"
#include "Input.hpp"
#include "Object.hpp"

// Таймер
float calculateDeltaTime(Ogre::Root* root, unsigned long& lastTime) {
    unsigned long currentTime = root->getTimer()->getMilliseconds();
    if (lastTime == 0) lastTime = currentTime;
    unsigned long timeDiff = currentTime - lastTime;
    lastTime = currentTime;
    return static_cast<float>(timeDiff) * 0.001f;
}

int main() {
    Engine engine;
    PhysicsManager physics;
    InputManager input;
    std::vector<GameObject*> spawnedCubes;

    if (!engine.initializeDefault(1920, 1080, "My Awesome Sandbox Game")) {
        std::cerr << "Engine failed to initialize!" << std::endl;
        return -1;
    }

    engine.loadSkybox("sky.oitd");
    engine.setAnisotropy(16.0f, "FloorMat");
    engine.FixWrap("FloorMat");
    physics.init();
    input.setCursorLock(true);
    HWND hwnd = nullptr;
    engine.window->getCustomAttribute("WINDOW", &hwnd);
    ObjectPlayer player(physics, engine, false, "Capsule");
    ObjectBox floor(physics, engine, true, "Floor");
    JPH::RVec3 floorPos = floor.GetPosition();
    floorPos.SetY(floorPos.GetY() - 10.0f);
    floor.SetPosition(floorPos);
    
    unsigned long lastTime = 0;
    float mouseSensitivity = 0.002f;
    Ogre::LogManager::getSingleton().setLogDetail(Ogre::LL_BOREME);


    while (!engine.window->isClosed()) {
        float dt = calculateDeltaTime(engine.root, lastTime);
        Ogre::Vector2 mouseDelta = input.updateMouse(hwnd);
        PlayerActions actions;
        actions.moveForward = input.isKeyDown('W');
        actions.moveBackward = input.isKeyDown('S');
        actions.moveLeft = input.isKeyDown('A');
        actions.moveRight = input.isKeyDown('D');
        actions.jump = input.isKeyDown(VK_SPACE);
        actions.grab = input.isKeyDown(VK_LBUTTON);
        actions.freeze = input.isKeyDown(VK_RBUTTON);

        if (input.isKeyDown('V')) {
            ObjectBox* obj = new ObjectBox(physics, engine, false, "Cube.002");
            Ogre::Vector3 spawnPos = engine.camera->getPosition() + engine.camera->getDirection() * 5.0f;
            obj->SetPosition(JPH::RVec3(spawnPos.x, spawnPos.y, spawnPos.z));
            spawnedCubes.push_back(obj);
        }

        
        engine.camera->yaw(Ogre::Radian(-mouseDelta.x * mouseSensitivity));
        engine.camera->pitch(Ogre::Radian(-mouseDelta.y * mouseSensitivity));

        
        physics.update(dt * 2.0f, [&]() {
            player.handleInputAndPhysics(
                physics,
                actions,
                engine.camera->getDirection(),
                engine.camera->getRight(),
                engine.camera->getPosition()
            );
            });

        
        player.updateCamera(engine.camera);
        player.Update();
        floor.Update();

        for (size_t i = 0; i < spawnedCubes.size(); ++i) {
            spawnedCubes[i]->Update();
        }

        
        engine.root->renderOneFrame();

        const Ogre::FrameStats* stats = engine.root->getFrameStats();
        std::string windowTitle = "My Game Sandbox | FPS: " + std::to_string(static_cast<int>(stats->getFps())) +
            " | Spawned Cubes: " + std::to_string(spawnedCubes.size());

        engine.window->setTitle(windowTitle);
        if (hwnd) {
            SetWindowTextA(hwnd, windowTitle.c_str());
        }

        
        MSG msg;
        while (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    for (auto* cube : spawnedCubes) {
        delete cube;
    }

    return 0;
}