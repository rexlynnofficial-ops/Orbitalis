#pragma once

#include <array>
#include <utility>

namespace orbitalis
{
    enum class ModifierType : int
    {
        wind = 0,
        vortex = 1,
        tether = 2,
        turbulence = 3,
        random = 4
    };

    constexpr bool isFieldType (ModifierType type) noexcept
    {
        return type != ModifierType::random;
    }

    struct MotionModifier
    {
        int id = 0;
        ModifierType type = ModifierType::wind;

        // 0 = field is always at full strength; 1 = field fully follows the
        // global energy envelope (Trigger or Follow mode).
        float energyAmount = 0.0f;

        // Wind: uniform directional field.
        float velocityX = 0.0f;
        float velocityY = 0.0f;
        float velocityZ = 0.0f;
        float accelerationX = 0.0f;
        float accelerationY = 0.0f;
        float accelerationZ = 0.0f;

        // Vortex: horizontal rotational field around a vertical axis.
        // Spin is the target rotation rate in Hz; Grip pulls tangential velocity
        // towards the target; Radius controls the smooth spatial falloff.
        float vortexCenterX = 0.0f;
        float vortexCenterZ = 0.0f;
        float vortexRadius = 10.0f;
        float vortexSpin = 0.5f;
        float vortexGrip = 2.0f;
        float vortexPull = 0.0f;

        // Tether: damped spring anchored to the base path plus an offset.
        float tetherAnchorX = 0.0f;
        float tetherAnchorY = 0.0f;
        float tetherAnchorZ = 0.0f;
        float tetherStiffness = 5.0f;
        float tetherDamping = 5.0f;

        // Turbulence: smooth noise force field.
        float turbulenceAmount = 0.5f;
        float turbulenceRate = 0.5f;

        // Random: smooth, bounded offset around the base motion.
        float randomAmount = 0.5f;
        float randomRate = 0.5f;
        bool enabled = true;

        void resetParameters() noexcept
        {
            MotionModifier defaults;
            defaults.id = id;
            defaults.type = type;
            defaults.enabled = enabled;
            *this = defaults;
        }
    };

    constexpr int maxModifiers = 16;
    constexpr int maxParticles = 16;

    struct MotionStack
    {
        int count = 0;
        int nextId = 1;
        std::array<MotionModifier, maxModifiers> modifiers {};

        bool canAdd() const noexcept
        {
            return count < maxModifiers;
        }

        int addModifier (ModifierType type)
        {
            if (! canAdd())
                return -1;

            auto& modifier = modifiers[(size_t) count];
            modifier = MotionModifier {};
            modifier.id = nextId++;
            modifier.type = type;
            return count++;
        }

        // Append a complete pair or leave the stack unchanged.
        bool appendPreset (int preset)
        {
            if (preset < 0 || preset > 3 || count > maxModifiers - 2)
                return false;
            const auto type = preset == 0 ? ModifierType::wind
                            : preset == 1 ? ModifierType::vortex
                            : preset == 2 ? ModifierType::turbulence : ModifierType::random;
            auto& source = modifiers[(size_t) addModifier (type)];
            auto& spring = modifiers[(size_t) addModifier (ModifierType::tether)];
            switch (preset)
            {
                case 0: source.velocityX = 2; spring.tetherStiffness = 3; break;
                case 1: source.vortexSpin = 0.35f; source.vortexPull = 3;
                        spring.tetherDamping = 1.5f; break;
                case 2: source.turbulenceAmount = 8; source.turbulenceRate = 2;
                        spring.tetherStiffness = 3; spring.tetherDamping = 2; break;
                case 3: source.randomAmount = 1.2f; source.randomRate = 3;
                        spring.tetherStiffness = 1; spring.tetherDamping = 0.4f; break;
            }
            return true;
        }

        int duplicateModifier (int index)
        {
            if (index < 0 || index >= count || ! canAdd())
                return -1;

            for (int i = count; i > index; --i)
                modifiers[(size_t) i] = modifiers[(size_t) (i - 1)];
            modifiers[(size_t) (index + 1)].id = nextId++;
            ++count;
            return index + 1;
        }

        void removeModifier (int index)
        {
            if (index < 0 || index >= count)
                return;

            for (int i = index; i + 1 < count; ++i)
                modifiers[(size_t) i] = modifiers[(size_t) (i + 1)];

            modifiers[(size_t) (count - 1)] = MotionModifier {};
            --count;
        }

        bool moveModifier (int index, int delta)
        {
            const int target = index + delta;

            if (index < 0 || index >= count || target < 0 || target >= count)
                return false;

            std::swap (modifiers[(size_t) index], modifiers[(size_t) target]);
            return true;
        }
    };
}
