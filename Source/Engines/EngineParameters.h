#pragma once

namespace pronto
{
// Normalised controls shared by the three sound engines. Mix and Output are external.
struct EngineParameters
{
    float tone = 0.5f;
    float drive = 0.0f;
    float degrade = 0.0f;
};
}
