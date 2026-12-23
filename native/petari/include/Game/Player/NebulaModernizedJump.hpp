#pragma once

class Mario;

// Nebula-Modernized gameplay tweaks for Mario jumps.
namespace NebulaModernizedJump {
    // Ground-pound landing recovery: jump with the same takeoff as jump + midair spin (tryJump then trySpinJump).
    void tryHipDropRecoveryJump(Mario& mario);
}  // namespace NebulaModernizedJump