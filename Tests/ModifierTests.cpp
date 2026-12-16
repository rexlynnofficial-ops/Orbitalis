#include "MotionEngine.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace orbitalis;

static void check (bool ok, const char* message)
{
    if (!ok) { std::cerr << message << '\n'; std::exit (1); }
}

static MotionEngine::Frame simulate (MotionModifier modifier, float energy, int steps)
{
    MotionStack stack;
    stack.count = 1;
    modifier.id = 1;
    modifier.energyAmount = 1;
    stack.modifiers[0] = modifier;
    MotionEngine engine;
    engine.prepare (48000);
    engine.updateVoiceOffsets (1, 0, 0, 0, 0, false);
    engine.applyModifierStackSnapshot (stack);
    MotionEngine::MotionParameters base;
    base.orbitRate = 0;
    MotionEngine::Frame result;
    for (int i = 0; i < steps; ++i)
        result = engine.tick (0, base, 1, energy, false);
    return result;
}

int main()
{
    for (int preset = 0; preset < 4; ++preset)
    {
        MotionStack pair;
        check (pair.appendPreset (preset) && pair.count == 2, "append pair");
        while (pair.count < 15) pair.addModifier (ModifierType::wind);
        check (!pair.appendPreset (preset) && pair.count == 15, "preset capacity");
    }
    auto velocity = [] (MotionEngine::Controls c, float z)
    {
        MotionEngine engine;
        engine.prepare (48000);
        engine.setControls (c, true);
        MotionStack wind;
        wind.addModifier (ModifierType::wind);
        wind.modifiers[0].velocityX = 10;
        wind.modifiers[0].accelerationX = 4;
        engine.applyModifierStackSnapshot (wind);
        engine.updateVoiceOffsets (1,0,0,0,0,false);
        MotionEngine::MotionParameters base;
        base.radius = 0;
        base.centerZ = z;
        MotionEngine::Frame f;
        for (int i=0; i<4800; ++i) f = engine.tick (0,base,1,1,false);
        return f.velocity[0];
    };
    MotionEngine::Controls controls;
    check (velocity (controls, 3) > 10.39f, "uncapped");
    controls.drag = 10;
    check (velocity (controls, 3) < 10.3f, "drag");
    controls.speed = 2;
    check (std::abs (velocity (controls, 3)-2) < 1.e-5f, "speed cap");
    controls.range = 2;
    check (velocity (controls, 3) == 0, "outside range");
    controls.range = 0;
    controls.focus = 1;
    check (velocity (controls, -3) == 0 && velocity (controls, 3) > 0, "direction");
    controls.strength[0] = 0;
    check (velocity (controls, 3) == 0, "slot automation");
    MotionStack stack;
    stack.addModifier (ModifierType::random);
    stack.addModifier (ModifierType::wind);
    stack.modifiers[0].enabled = false;
    stack.modifiers[0].randomAmount = 7;
    check (stack.duplicateModifier (0) == 1, "copy adjacent");
    auto& copy = stack.modifiers[1];
    check (copy.id != stack.modifiers[0].id && copy.randomAmount == 7 && !copy.enabled
           && stack.modifiers[2].type == ModifierType::wind, "copy settings and preserve next item");
    const auto id = copy.id;
    copy.resetParameters();
    check (copy.id == id && !copy.enabled && copy.type == ModifierType::random
           && copy.randomAmount == 0.5f && stack.modifiers[0].randomAmount == 7, "independent reset");
    while (stack.canAdd()) stack.addModifier (ModifierType::wind);
    check (stack.duplicateModifier (0) == -1 && stack.count == maxModifiers, "capacity");

    for (auto type : {ModifierType::wind, ModifierType::vortex, ModifierType::tether,
                      ModifierType::turbulence, ModifierType::random})
    {
        MotionModifier m;
        m.type = type;
        m.velocityX = 2;
        m.tetherAnchorX = 1;
        const std::array<float, 3> origin {0, 0, 3};
        check (simulate (m, 0, 2048).position == origin, "zero energy");
        const auto active = simulate (m, 1, 2048);
        check (active.position != origin, "active displacement");
        check (simulate (m, 1, 2048).position == active.position, "repeatability");
        if (type == ModifierType::vortex)
        {
            const auto full = simulate (m, 1, 1).velocity[0];
            check (full > 0 && std::abs (simulate (m, 0.5f, 1).velocity[0] / full - 0.5f) < 1e-5f,
                   "vortex energy applied once");
            m.vortexSpin *= -1;
            check (simulate (m, 1, 1).velocity[0] == -full, "reverse spin");
        }
        m.enabled = false;
        check (simulate (m, 1, 2048).position == origin, "bypass");
    }
}
