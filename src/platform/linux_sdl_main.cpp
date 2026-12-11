#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "core/command_queue.hpp"
#include "core/dsp_engines.hpp"
#include "core/patch_core.hpp"
#include "core/snapshot_buffer.hpp"
#include "gfx/shaders.hpp"

using PFNGLCREATESHADERPROC        = GLuint (APIENTRY *)(GLenum);
using PFNGLSHADERSOURCEPROC       = void   (APIENTRY *)(GLuint, GLsizei, const GLchar* const*, const GLint*);
using PFNGLCOMPILESHADERPROC      = void   (APIENTRY *)(GLuint);
using PFNGLGETSHADERIVPROC        = void   (APIENTRY *)(GLuint, GLenum, GLint*);
using PFNGLGETSHADERINFOLOGPROC   = void   (APIENTRY *)(GLuint, GLsizei, GLsizei*, GLchar*);
using PFNGLCREATEPROGRAMPROC       = GLuint (APIENTRY *)(void);
using PFNGLATTACHSHADERPROC       = void   (APIENTRY *)(GLuint, GLuint);
using PFNGLLINKPROGRAMPROC        = void   (APIENTRY *)(GLuint);
using PFNGLGETPROGRAMIVPROC       = void   (APIENTRY *)(GLuint, GLenum, GLint*);
using PFNGLGETPROGRAMINFOLOGPROC  = void   (APIENTRY *)(GLuint, GLsizei, GLsizei*, GLchar*);
using PFNGLUSEPROGRAMPROC         = void   (APIENTRY *)(GLuint);
using PFNGLDELETESHADERPROC       = void   (APIENTRY *)(GLuint);
using PFNGLDELETEPROGRAMPROC      = void   (APIENTRY *)(GLuint);
using PFNGLGENVERTEXARRAYSPROC    = void   (APIENTRY *)(GLsizei, GLuint*);
using PFNGLBINDVERTEXARRAYPROC    = void   (APIENTRY *)(GLuint);
using PFNGLDELETEVERTEXARRAYSPROC = void   (APIENTRY *)(GLsizei, const GLuint*);
using PFNGLGETUNIFORMLOCATIONPROC = GLint  (APIENTRY *)(GLuint, const GLchar*);
using PFNGLUNIFORM1FPROC          = void   (APIENTRY *)(GLint, GLfloat);
using PFNGLUNIFORM1IPROC          = void   (APIENTRY *)(GLint, GLint);
using PFNGLUNIFORM1IVPROC         = void   (APIENTRY *)(GLint, GLsizei, const GLint*);
using PFNGLUNIFORM1FVPROC         = void   (APIENTRY *)(GLint, GLsizei, const GLfloat*);
using PFNGLUNIFORM2FPROC          = void   (APIENTRY *)(GLint, GLfloat, GLfloat);
using PFNGLUNIFORM4FVPROC         = void   (APIENTRY *)(GLint, GLsizei, const GLfloat*);
using PFNGLUNIFORMIV4FVPROC        = void   (APIENTRY *)(GLint, GLsizei, const GLint*);

struct GlFuncs {
    PFNGLCREATESHADERPROC        CreateShader        = nullptr;
    PFNGLSHADERSOURCEPROC       ShaderSource      = nullptr;
    PFNGLCOMPILESHADERPROC      CompileShader     = nullptr;
    PFNGLGETSHADERIVPROC        GetShaderiv       = nullptr;
    PFNGLGETSHADERINFOLOGPROC   GetShaderInfoLog  = nullptr;
    PFNGLCREATEPROGRAMPROC       CreateProgram     = nullptr;
    PFNGLATTACHSHADERPROC       AttachShader      = nullptr;
    PFNGLLINKPROGRAMPROC        LinkProgram       = nullptr;
    PFNGLGETPROGRAMIVPROC       GetProgramiv      = nullptr;
    PFNGLGETPROGRAMINFOLOGPROC  GetProgramInfoLog = nullptr;
    PFNGLUSEPROGRAMPROC         UseProgram        = nullptr;
    PFNGLDELETESHADERPROC       DeleteShader      = nullptr;
    PFNGLDELETEPROGRAMPROC      DeleteProgram     = nullptr;
    PFNGLGENVERTEXARRAYSPROC    GenVertexArrays   = nullptr;
    PFNGLBINDVERTEXARRAYPROC    BindVertexArray   = nullptr;
    PFNGLDELETEVERTEXARRAYSPROC DeleteVertexArrays= nullptr;
    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation= nullptr;
    PFNGLUNIFORM1FPROC          Uniform1f         = nullptr;
    PFNGLUNIFORM1IPROC          Uniform1i         = nullptr;
    PFNGLUNIFORM1IVPROC         Uniform1iv        = nullptr;
    PFNGLUNIFORM1FVPROC         Uniform1fv        = nullptr;
    PFNGLUNIFORM2FPROC          Uniform2f         = nullptr;
    PFNGLUNIFORM4FVPROC         Uniform4fv        = nullptr;
    PFNGLUNIFORMIV4FVPROC       Uniform4iv        = nullptr;

    bool load() noexcept {
        auto loadProc = [](const char* name) { return SDL_GL_GetProcAddress(name); };
        CreateShader        = reinterpret_cast<PFNGLCREATESHADERPROC>(loadProc("glCreateShader"));
        ShaderSource      = reinterpret_cast<PFNGLSHADERSOURCEPROC>(loadProc("glShaderSource"));
        CompileShader     = reinterpret_cast<PFNGLCOMPILESHADERPROC>(loadProc("glCompileShader"));
        GetShaderiv       = reinterpret_cast<PFNGLGETSHADERIVPROC>(loadProc("glGetShaderiv"));
        GetShaderInfoLog  = reinterpret_cast<PFNGLGETSHADERINFOLOGPROC>(loadProc("glGetShaderInfoLog"));
        CreateProgram     = reinterpret_cast<PFNGLCREATEPROGRAMPROC>(loadProc("glCreateProgram"));
        AttachShader      = reinterpret_cast<PFNGLATTACHSHADERPROC>(loadProc("glAttachShader"));
        LinkProgram       = reinterpret_cast<PFNGLLINKPROGRAMPROC>(loadProc("glLinkProgram"));
        GetProgramiv      = reinterpret_cast<PFNGLGETPROGRAMIVPROC>(loadProc("glGetProgramiv"));
        GetProgramInfoLog = reinterpret_cast<PFNGLGETPROGRAMINFOLOGPROC>(loadProc("glGetProgramInfoLog"));
        UseProgram        = reinterpret_cast<PFNGLUSEPROGRAMPROC>(loadProc("glUseProgram"));
        DeleteShader      = reinterpret_cast<PFNGLDELETESHADERPROC>(loadProc("glDeleteShader"));
        DeleteProgram     = reinterpret_cast<PFNGLDELETEPROGRAMPROC>(loadProc("glDeleteProgram"));
        GenVertexArrays   = reinterpret_cast<PFNGLGENVERTEXARRAYSPROC>(loadProc("glGenVertexArrays"));
        BindVertexArray   = reinterpret_cast<PFNGLBINDVERTEXARRAYPROC>(loadProc("glBindVertexArray"));
        DeleteVertexArrays= reinterpret_cast<PFNGLDELETEVERTEXARRAYSPROC>(loadProc("glDeleteVertexArrays"));
        GetUniformLocation= reinterpret_cast<PFNGLGETUNIFORMLOCATIONPROC>(loadProc("glGetUniformLocation"));
        Uniform1f         = reinterpret_cast<PFNGLUNIFORM1FPROC>(loadProc("glUniform1f"));
        Uniform1i         = reinterpret_cast<PFNGLUNIFORM1IPROC>(loadProc("glUniform1i"));
        Uniform1iv        = reinterpret_cast<PFNGLUNIFORM1IVPROC>(loadProc("glUniform1iv"));
        Uniform1fv        = reinterpret_cast<PFNGLUNIFORM1FVPROC>(loadProc("glUniform1fv"));
        Uniform2f         = reinterpret_cast<PFNGLUNIFORM2FPROC>(loadProc("glUniform2f"));
        Uniform4fv        = reinterpret_cast<PFNGLUNIFORM4FVPROC>(loadProc("glUniform4fv"));
        Uniform4iv        = reinterpret_cast<PFNGLUNIFORMIV4FVPROC>(loadProc("glUniform4iv"));

        return CreateShader && ShaderSource && CompileShader && GetShaderiv &&
               GetShaderInfoLog && CreateProgram && AttachShader && LinkProgram &&
               GetProgramiv && GetProgramInfoLog && UseProgram && DeleteShader &&
               DeleteProgram && GenVertexArrays && BindVertexArray &&
               DeleteVertexArrays && GetUniformLocation && Uniform1f && Uniform1i &&
               Uniform1iv && Uniform1fv && Uniform2f && Uniform4fv && Uniform4iv;
    }
};

namespace synaps::cells {

struct AudioRuntime {
    PatchCore core {};
    std::array<dsp::CellDspContext, MAX_CELLS> cellDsp {};
    std::array<ProximityLinkVisualState, MAX_PROXIMITY_LINKS> proxLinks {};
    SpscCommandQueue<256> cmdQueue {};
    LockFreeSnapshotBuffer snapshotBuf {};
    float sampleRate = 48000.0f;
};

inline const char* engineName(SoundEngineType e) noexcept {
    switch (e) {
        case SoundEngineType::FmDrone:        return "FmDrone";
        case SoundEngineType::WavefoldPad:    return "WavefoldPad";
        case SoundEngineType::NoiseResonator: return "NoiseResonator";
        case SoundEngineType::PercBurst:      return "PercBurst";
        default:                              return "Unknown";
    }
}

inline CellId allocateCellSlot(AudioRuntime& rt) noexcept {
    PatchCore& core = rt.core;
    for (CellId i = 0; i < MAX_CELLS; ++i) {
        if (!core.cells[i].active) {
            core.cells[i] = Cell{};
            core.cells[i].id = i;
            core.cells[i].active = true;
            rt.cellDsp[i].filter.reset();
            rt.cellDsp[i].rng = 0x5A17C3D9u ^ (static_cast<std::uint32_t>(i) * 0x9E3779B9u);
            rt.cellDsp[i].pitchEnv = 0.0f;
            return i;
        }
    }
    return INVALID_CELL;
}

inline void addConnection(PatchCore& core, CellId src, CellId dst, ConnectionMode mode, float amt) noexcept {
    if (src >= MAX_CELLS || dst >= MAX_CELLS || src == dst) return;
    for (Connection& existing : core.connections) {
        if (existing.active && existing.source == src && existing.target == dst && existing.mode == mode) {
            existing.amount = amt;
            existing.activity = 1.0f;
            return;
        }
    }
    for (ConnectionId i = 0; i < MAX_CONNECTIONS; ++i) {
        if (!core.connections[i].active) {
            core.connections[i].id = i;
            core.connections[i].active = true;
            core.connections[i].source = src;
            core.connections[i].target = dst;
            core.connections[i].mode = mode;
            core.connections[i].amount = amt;
            core.connections[i].activity = 1.0f;
            return;
        }
    }
}

inline void removeConnections(PatchCore& core, CellId idA, CellId idB, bool removeLastForCellA) noexcept {
    if (removeLastForCellA && idA < MAX_CELLS) {
        for (std::size_t idx = MAX_CONNECTIONS; idx > 0; --idx) {
            Connection& conn = core.connections[idx - 1];
            if (conn.active && (conn.source == idA || conn.target == idA)) {
                conn.active = false;
                conn.activity = 0.0f;
                return;
            }
        }
        return;
    }

    for (Connection& conn : core.connections) {
        if (!conn.active) continue;
        const bool directPair = (idA < MAX_CELLS && idB < MAX_CELLS && idA != idB) &&
                                ((conn.source == idA && conn.target == idB) ||
                                 (conn.source == idB && conn.target == idA));
        const bool singleCellAll = (idA < MAX_CELLS && idB == INVALID_CELL) &&
                                   (conn.source == idA || conn.target == idA);
        if (directPair || singleCellAll) {
            conn.active = false;
            conn.activity = 0.0f;
        }
    }
}

inline void removeCellSlot(AudioRuntime& rt, CellId id) noexcept {
    if (id >= MAX_CELLS) return;
    PatchCore& core = rt.core;
    core.cells[id].active = false;
    core.cells[id].id = INVALID_CELL;
    rt.cellDsp[id].filter.reset();
    rt.cellDsp[id].pitchEnv = 0.0f;
    removeConnections(core, id, INVALID_CELL, false);
}

inline void applyCommands(AudioRuntime& rt) noexcept {
    PatchCore& core = rt.core;
    Command cmd {};
    while (rt.cmdQueue.pop(cmd)) {
        switch (cmd.type) {
            case CommandType::MoveCell: {
                if (cmd.idA < MAX_CELLS && core.cells[cmd.idA].active) {
                    core.cells[cmd.idA].pos.x = std::clamp(cmd.vec.x, -1.0f, 1.0f);
                    core.cells[cmd.idA].pos.y = std::clamp(cmd.vec.y, -1.0f, 1.0f);
                }
                break;
            }
            case CommandType::SetCellRadius: {
                if (cmd.idA < MAX_CELLS && core.cells[cmd.idA].active) {
                    core.cells[cmd.idA].targetRadius = std::clamp(cmd.fA, 0.03f, 0.35f);
                }
                break;
            }
            case CommandType::ConnectCells: {
                if (cmd.idA < MAX_CELLS && cmd.idB < MAX_CELLS &&
                    cmd.idA != cmd.idB &&
                    core.cells[cmd.idA].active && core.cells[cmd.idB].active) {
                    ConnectionMode mode = ConnectionMode::FmMod;
                    float amount = (cmd.fA > 0.01f) ? cmd.fA : 0.65f;
                    if (core.cells[cmd.idA].kind == CellKind::Pulse &&
                        core.cells[cmd.idB].kind == CellKind::Sound) {
                        mode = ConnectionMode::Trigger;
                        amount = 1.0f;
                    } else if (cmd.u8A != 0u) {
                        mode = static_cast<ConnectionMode>(cmd.u8A);
                    }
                    addConnection(core, cmd.idA, cmd.idB, mode, amount);
                }
                break;
            }
            case CommandType::DisconnectCells: {
                removeConnections(core, cmd.idA, cmd.idB, cmd.u8A != 0u);
                break;
            }
            case CommandType::RemoveCell: {
                removeCellSlot(rt, cmd.idA);
                break;
            }
            case CommandType::SpawnSoundCell: {
                const CellId id = allocateCellSlot(rt);
                if (id != INVALID_CELL) {
                    Cell& c = core.cells[id];
                    c.kind = CellKind::Sound;
                    c.pos.x = std::clamp(cmd.vec.x, -1.0f, 1.0f);
                    c.pos.y = std::clamp(cmd.vec.y, -1.0f, 1.0f);
                    c.radius = (cmd.fA > 0.02f) ? cmd.fA : 0.11f;
                    c.targetRadius = c.radius;
                    c.paletteIndex = cmd.u8A;
                    c.sound.engine = static_cast<SoundEngineType>(cmd.u8A % 4u);
                    c.sound.baseFreqHz = 82.4f + static_cast<float>(id) * 27.5f;
                    c.sound.baseCutoffHz = 1400.0f;
                    c.sound.resonance = 0.35f;
                    c.sound.driveOrFold = 0.45f;
                    c.sound.gain = 0.35f;
                    c.sound.envValue = 0.85f;
                }
                break;
            }
            case CommandType::SpawnPulseCell: {
                const CellId id = allocateCellSlot(rt);
                if (id != INVALID_CELL) {
                    Cell& c = core.cells[id];
                    c.kind = CellKind::Pulse;
                    c.pos.x = std::clamp(cmd.vec.x, -1.0f, 1.0f);
                    c.pos.y = std::clamp(cmd.vec.y, -1.0f, 1.0f);
                    c.radius = 0.075f;
                    c.targetRadius = 0.075f;
                    c.paletteIndex = cmd.u8A;
                    c.pulse.rateHz = (cmd.fA > 0.1f) ? cmd.fA : 2.5f;
                    c.pulse.triggerFlash = 1.0f;
                }
                break;
            }
            case CommandType::CycleSoundEngine: {
                if (cmd.idA < MAX_CELLS && core.cells[cmd.idA].active &&
                    core.cells[cmd.idA].kind == CellKind::Sound) {
                    auto& eng = core.cells[cmd.idA].sound.engine;
                    const std::uint8_t nextEng = static_cast<std::uint8_t>((static_cast<std::uint8_t>(eng) + 1u) % 4u);
                    eng = static_cast<SoundEngineType>(nextEng);
                    rt.cellDsp[cmd.idA].filter.reset();
                }
                break;
            }
            default:
                break;
        }
    }
}

inline void processAudioBlock(AudioRuntime& rt, float* stereoOut, int numFrames) noexcept {
    PatchCore& core = rt.core;
    applyCommands(rt);

    const float dt = static_cast<float>(numFrames) / rt.sampleRate;
    std::array<bool, MAX_CELLS> triggered {};
    std::array<float, MAX_CELLS> fmAmt {};
    std::array<float, MAX_CELLS> ringAmt {};
    std::array<float, MAX_CELLS> foldBoost {};
    std::array<float, MAX_CELLS> pitchOct {};
    std::array<float, MAX_CELLS> cutoffScale {};
    cutoffScale.fill(1.0f);

    for (CellId i = 0; i < MAX_CELLS; ++i) {
        Cell& c = core.cells[i];
        if (!c.active) continue;
        c.radius += (c.targetRadius - c.radius) * std::min(1.0f, dt * 12.0f);

        if (c.kind == CellKind::Pulse) {
            c.pulse.triggerFlash = std::max(0.0f, c.pulse.triggerFlash - dt * 4.5f);
            const float nextP = c.pulse.phase + c.pulse.rateHz * dt;
            if (nextP >= 1.0f) {
                c.pulse.phase = nextP - std::floor(nextP);
                c.pulse.triggerFlash = 1.0f;
                for (const Connection& conn : core.connections) {
                    if (conn.active && conn.source == c.id && conn.mode == ConnectionMode::Trigger &&
                        conn.target < MAX_CELLS && core.cells[conn.target].active) {
                        triggered[conn.target] = true;
                    }
                }
            } else {
                c.pulse.phase = nextP;
            }
        }
    }

    for (Connection& conn : core.connections) {
        if (!conn.active || conn.source >= MAX_CELLS || conn.target >= MAX_CELLS) continue;
        const Cell& src = core.cells[conn.source];
        const Cell& dst = core.cells[conn.target];
        if (!src.active || !dst.active) continue;

        if (conn.mode == ConnectionMode::FmMod && dst.kind == CellKind::Sound) {
            fmAmt[conn.target] += std::abs(conn.amount) * 2.5f;
            conn.activity = 0.4f + 0.6f * std::abs(conn.amount);
        } else if (conn.mode == ConnectionMode::RingMod && dst.kind == CellKind::Sound) {
            ringAmt[conn.target] = std::clamp(ringAmt[conn.target] + std::abs(conn.amount), 0.0f, 1.0f);
            conn.activity = 0.4f + 0.6f * std::abs(conn.amount);
        } else if (conn.mode == ConnectionMode::FilterCutoff && dst.kind == CellKind::Sound) {
            cutoffScale[conn.target] = std::clamp(cutoffScale[conn.target] * std::pow(2.0f, conn.amount), 0.15f, 4.0f);
            conn.activity = 0.35f + 0.65f * std::abs(conn.amount);
        } else if (conn.mode == ConnectionMode::PitchOffset && dst.kind == CellKind::Sound) {
            pitchOct[conn.target] += conn.amount;
            conn.activity = 0.35f + 0.65f * std::abs(conn.amount);
        } else if (conn.mode == ConnectionMode::Trigger && src.kind == CellKind::Pulse) {
            conn.activity = std::max(conn.activity - dt * 2.5f, src.pulse.triggerFlash);
        }
    }

    std::size_t proxCount = 0;
    for (CellId a = 0; a < MAX_CELLS; ++a) {
        if (!core.cells[a].active) continue;
        for (CellId b = static_cast<CellId>(a + 1); b < MAX_CELLS; ++b) {
            if (!core.cells[b].active) continue;

            const Cell& ca = core.cells[a];
            const Cell& cb = core.cells[b];
            const float dx = cb.pos.x - ca.pos.x;
            const float dy = cb.pos.y - ca.pos.y;
            const float dist = std::sqrt(dx * dx + dy * dy);
            const float linkRange = std::max(0.05f, (ca.radius + cb.radius) * 1.45f);

            if (dist < linkRange) {
                const float strength = std::clamp((linkRange - dist) / linkRange, 0.0f, 1.0f);
                ConnectionMode mode = ConnectionMode::RingMod;

                if (ca.kind == CellKind::Sound && cb.kind == CellKind::Sound) {
                    ringAmt[a] = std::clamp(ringAmt[a] + strength * 0.75f, 0.0f, 1.0f);
                    ringAmt[b] = std::clamp(ringAmt[b] + strength * 0.75f, 0.0f, 1.0f);
                    foldBoost[a] = std::clamp(foldBoost[a] + strength * 0.65f, 0.0f, 1.5f);
                    foldBoost[b] = std::clamp(foldBoost[b] + strength * 0.65f, 0.0f, 1.5f);

                    const float cutFactorA = std::pow(2.0f, strength * 1.35f);
                    const float cutFactorB = std::pow(2.0f, -strength * 0.85f);
                    cutoffScale[a] = std::clamp(cutoffScale[a] * cutFactorA, 0.15f, 4.0f);
                    cutoffScale[b] = std::clamp(cutoffScale[b] * (strength > 0.5f ? cutFactorA : cutFactorB), 0.15f, 4.0f);
                    mode = (strength > 0.55f) ? ConnectionMode::RingMod : ConnectionMode::FilterCutoff;
                } else if (ca.kind == CellKind::Pulse && cb.kind == CellKind::Sound) {
                    mode = ConnectionMode::Trigger;
                    cutoffScale[b] = std::clamp(cutoffScale[b] * std::pow(2.0f, strength * ca.pulse.triggerFlash), 0.15f, 4.0f);
                    if (ca.pulse.triggerFlash > 0.85f && strength > 0.4f) {
                        triggered[b] = true;
                    }
                } else if (ca.kind == CellKind::Sound && cb.kind == CellKind::Pulse) {
                    mode = ConnectionMode::Trigger;
                    cutoffScale[a] = std::clamp(cutoffScale[a] * std::pow(2.0f, strength * cb.pulse.triggerFlash), 0.15f, 4.0f);
                    if (cb.pulse.triggerFlash > 0.85f && strength > 0.4f) {
                        triggered[a] = true;
                    }
                }

                if (proxCount < MAX_PROXIMITY_LINKS) {
                    rt.proxLinks[proxCount++] = ProximityLinkVisualState{
                        true, a, b, mode, strength
                    };
                }
            }
        }
    }

    double sumSq = 0.0;

    for (int n = 0; n < numFrames; ++n) {
        float mixL = 0.0f;
        float mixR = 0.0f;

        for (CellId i = 0; i < MAX_CELLS; ++i) {
            Cell& c = core.cells[i];
            if (!c.active || c.kind != CellKind::Sound) continue;

            SoundCellState& s = c.sound;
            const float baseFreq = std::max(25.0f, s.baseFreqHz * std::pow(2.0f, c.pos.x * 1.2f + pitchOct[i]));
            const float cutoffHz = std::clamp(s.baseCutoffHz * std::pow(2.0f, c.pos.y * 1.6f) * cutoffScale[i], 30.0f, 16000.0f);
            const bool trigNow = (n == 0) && triggered[i];

            dsp::CellModInputs modIn {};
            modIn.freqHz     = baseFreq;
            modIn.cutoffHz   = cutoffHz;
            modIn.fmIndex    = fmAmt[i];
            modIn.ringAmt    = ringAmt[i];
            modIn.foldBoost  = foldBoost[i];
            modIn.triggerNow = trigNow;

            const float sample = dsp::renderSoundCellSample(
                c, rt.cellDsp[i], modIn, rt.sampleRate);

            const float pan = std::clamp((c.pos.x + 1.0f) * 0.5f, 0.0f, 1.0f);
            mixL += sample * std::cos(pan * 1.5707963f);
            mixR += sample * std::sin(pan * 1.5707963f);
        }

        const float outL = dsp::fastTanh(mixL * core.masterGain);
        const float outR = dsp::fastTanh(mixR * core.masterGain);
        stereoOut[n * 2 + 0] = outL;
        stereoOut[n * 2 + 1] = outR;
        sumSq += 0.5 * (static_cast<double>(outL) * outL + static_cast<double>(outR) * outR);
        ++core.sampleCounter;
    }

    const float rms = static_cast<float>(std::sqrt(sumSq / std::max(numFrames, 1)));
    rt.snapshotBuf.publish(core, rms, rt.proxLinks, proxCount);
}

void sdlAudioCallback(void* userdata, Uint8* stream, int len) {
    auto* rt = static_cast<AudioRuntime*>(userdata);
    auto* out = reinterpret_cast<float*>(stream);
    const int numFrames = len / static_cast<int>(sizeof(float) * 2);
    if (numFrames > 0) {
        processAudioBlock(*rt, out, numFrames);
    }
}

} // namespace synaps::cells

static GLuint compileShader(const GlFuncs& gl, GLenum type, const char* src) {
    GLuint s = gl.CreateShader(type);
    gl.ShaderSource(s, 1, &src, nullptr);
    gl.CompileShader(s);
    GLint ok = 0;
    gl.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        gl.GetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::fprintf(stderr, "Shader-Fehler: %s\n", log);
        gl.DeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint buildProgram(const GlFuncs& gl, const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileShader(gl, GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileShader(gl, GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) return 0;

    GLuint prog = gl.CreateProgram();
    gl.AttachShader(prog, vs);
    gl.AttachShader(prog, fs);
    gl.LinkProgram(prog);
    gl.DeleteShader(vs);
    gl.DeleteShader(fs);

    GLint ok = 0;
    gl.GetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        gl.GetProgramInfoLog(prog, sizeof(log), nullptr, log);
        std::fprintf(stderr, "Link-Fehler: %s\n", log);
        gl.DeleteProgram(prog);
        return 0;
    }
    return prog;
}

int main() {
    using namespace synaps::cells;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        std::fprintf(stderr, "SDL_Init fehlgeschlagen: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    const int initW = 1024;
    const int initH = 768;
    SDL_Window* win = SDL_CreateWindow(
        "synapsCELLS - Debian Prototype",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        initW, initH, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);

    if (!win) {
        std::fprintf(stderr, "SDL_CreateWindow fehlgeschlagen: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext glCtx = SDL_GL_CreateContext(win);
    SDL_GL_MakeCurrent(win, glCtx);
    SDL_GL_SetSwapInterval(1);

    GlFuncs gl {};
    if (!gl.load()) {
        std::fprintf(stderr, "OpenGL-Funktionen konnten nicht geladen werden.\n");
        SDL_GL_DeleteContext(glCtx);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    AudioRuntime rt {};
    const CellId s0 = allocateCellSlot(rt);
    rt.core.cells[s0].kind = CellKind::Sound;
    rt.core.cells[s0].pos = {-0.35f, 0.0f};
    rt.core.cells[s0].radius = rt.core.cells[s0].targetRadius = 0.13f;
    rt.core.cells[s0].paletteIndex = 0;
    rt.core.cells[s0].sound.engine = SoundEngineType::FmDrone;
    rt.core.cells[s0].sound.baseFreqHz = 110.0f;
    rt.core.cells[s0].sound.gain = 0.35f;

    const CellId s1 = allocateCellSlot(rt);
    rt.core.cells[s1].kind = CellKind::Sound;
    rt.core.cells[s1].pos = {0.35f, 0.15f};
    rt.core.cells[s1].radius = rt.core.cells[s1].targetRadius = 0.11f;
    rt.core.cells[s1].paletteIndex = 1;
    rt.core.cells[s1].sound.engine = SoundEngineType::WavefoldPad;
    rt.core.cells[s1].sound.baseFreqHz = 165.0f;
    rt.core.cells[s1].sound.gain = 0.30f;

    const CellId p0 = allocateCellSlot(rt);
    rt.core.cells[p0].kind = CellKind::Pulse;
    rt.core.cells[p0].pos = {0.0f, -0.35f};
    rt.core.cells[p0].radius = rt.core.cells[p0].targetRadius = 0.075f;
    rt.core.cells[p0].paletteIndex = 2;
    rt.core.cells[p0].pulse.rateHz = 2.5f;

    addConnection(rt.core, p0, s0, ConnectionMode::Trigger, 1.0f);
    addConnection(rt.core, p0, s1, ConnectionMode::Trigger, 1.0f);
    addConnection(rt.core, s1, s0, ConnectionMode::FmMod, 0.6f);

    SDL_AudioSpec want {}, have {};
    want.freq = 48000;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 256;
    want.callback = sdlAudioCallback;
    want.userdata = &rt;

    SDL_AudioDeviceID audioDev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (audioDev == 0) {
        std::fprintf(stderr, "Warnung: Kein Audio-Device geoeffnet (%s), laufe stumm weiter.\n", SDL_GetError());
    } else {
        rt.sampleRate = static_cast<float>(have.freq);
        SDL_PauseAudioDevice(audioDev, 0);
    }

    GLuint prog = buildProgram(gl, gfx::kVertexShaderSrc, gfx::kFragmentShaderSrc);
    GLuint vao = 0;
    gl.GenVertexArrays(1, &vao);
    gl.BindVertexArray(vao);

    const GLint locRes        = gl.GetUniformLocation(prog, "uResolution");
    const GLint locTime       = gl.GetUniformLocation(prog, "uTime");
    const GLint locMaster     = gl.GetUniformLocation(prog, "uMasterGlow");
    const GLint locDraftAct   = gl.GetUniformLocation(prog, "uDraftActive");
    const GLint locDraftLine  = gl.GetUniformLocation(prog, "uDraftLine");
    const GLint locCCount     = gl.GetUniformLocation(prog, "uCellCount");
    const GLint locCGeom      = gl.GetUniformLocation(prog, "uCellGeom");
    const GLint locCState     = gl.GetUniformLocation(prog, "uCellState");
    const GLint locCPal       = gl.GetUniformLocation(prog, "uCellPalette");
    const GLint locConnCnt    = gl.GetUniformLocation(prog, "uConnCount");
    const GLint locConnMeta   = gl.GetUniformLocation(prog, "uConnMeta");
    const GLint locConnAct    = gl.GetUniformLocation(prog, "uConnActivity");

    RenderSnapshot snap {};
    std::uint64_t seenGen = 0;
    CellId selectedCell = s0;
    CellId draggedCell = INVALID_CELL;
    CellId connectSourceCell = INVALID_CELL;
    Vec2 draftStart {0.0f, 0.0f};
    Vec2 draftCurrent {0.0f, 0.0f};
    float desiredRadius = 0.12f;
    std::uint8_t spawnCounter = 0;
    const Uint64 startTicks = SDL_GetPerformanceCounter();
    const double perfFreq = static_cast<double>(SDL_GetPerformanceFrequency());

    std::printf("Steuerung: Linksklick+Ziehen = Bewegen | Shift+Linksklick = Verbinden (mit Vorschau) | Shift+Mittelklick = Links loeschen | U = Letzten Link loeschen | Mausrad = Radius | Mittelklick/Entf = Zelle loeschen | Rechtsklick = Spawnen | E = Engine | ESC = Ende\n");

    bool running = true;
    while (running) {
        int w = initW, h = initH;
        SDL_GetWindowSize(win, &w, &h);
        const float aspect = static_cast<float>(w) / static_cast<float>(std::max(h, 1));

        auto toNormPos = [&](int px, int py) -> Vec2 {
            const float nx = (static_cast<float>(px) / static_cast<float>(std::max(w, 1))) * 2.0f - 1.0f;
            const float ny = 1.0f - (static_cast<float>(py) / static_cast<float>(std::max(h, 1))) * 2.0f;
            return Vec2{std::clamp(nx, -1.0f, 1.0f), std::clamp(ny, -1.0f, 1.0f)};
        };

        auto pickCell = [&](Vec2 pos, float minPickRadius) -> CellId {
            float bestDist = minPickRadius;
            CellId hit = INVALID_CELL;
            for (std::size_t i = 0; i < MAX_CELLS; ++i) {
                const auto& c = snap.cells[i];
                if (!c.active) continue;
                const float dx = (c.pos.x - pos.x) * aspect;
                const float dy = (c.pos.y - pos.y);
                const float d = std::sqrt(dx * dx + dy * dy);
                if (d < std::max(c.radius * 1.35f, bestDist)) {
                    bestDist = d;
                    hit = static_cast<CellId>(i);
                }
            }
            return hit;
        };

        SDL_Event ev {};
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_KEYDOWN) {
                if (ev.key.keysym.sym == SDLK_ESCAPE) {
                    running = false;
                } else if (ev.key.keysym.sym == SDLK_e && selectedCell < MAX_CELLS &&
                           snap.cells[selectedCell].active && snap.cells[selectedCell].kind == CellKind::Sound) {
                    rt.cmdQueue.push(Command{CommandType::CycleSoundEngine, selectedCell, INVALID_CELL, 0, 0.0f, {}});
                    SDL_LockAudioDevice(audioDev);
                    const auto curEng = rt.core.cells[selectedCell].sound.engine;
                    const auto nextEng = static_cast<SoundEngineType>((static_cast<std::uint8_t>(curEng) + 1u) % 4u);
                    SDL_UnlockAudioDevice(audioDev);
                    std::printf("Zelle %u -> Engine: %s\n",
                                static_cast<unsigned>(selectedCell), engineName(nextEng));
                } else if (ev.key.keysym.sym == SDLK_u && selectedCell < MAX_CELLS && snap.cells[selectedCell].active) {
                    rt.cmdQueue.push(Command{CommandType::DisconnectCells, selectedCell, INVALID_CELL, 1, 0.0f, {}});
                    std::printf("Letzte Verbindung von Zelle %u entfernt\n", static_cast<unsigned>(selectedCell));
                } else if ((ev.key.keysym.sym == SDLK_BACKSPACE || ev.key.keysym.sym == SDLK_DELETE) &&
                           selectedCell < MAX_CELLS && snap.cells[selectedCell].active) {
                    rt.cmdQueue.push(Command{CommandType::RemoveCell, selectedCell, INVALID_CELL, 0, 0.0f, {}});
                    std::printf("Zelle %u entfernt\n", static_cast<unsigned>(selectedCell));
                    selectedCell = INVALID_CELL;
                }
            } else if (ev.type == SDL_MOUSEWHEEL) {
                if (selectedCell < MAX_CELLS && snap.cells[selectedCell].active) {
                    desiredRadius = std::clamp(desiredRadius + static_cast<float>(ev.wheel.y) * 0.015f, 0.03f, 0.35f);
                    rt.cmdQueue.push(Command{CommandType::SetCellRadius, selectedCell, INVALID_CELL, 0, desiredRadius, {}});
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
                const Vec2 mpos = toNormPos(ev.button.x, ev.button.y);
                const bool shiftHeld = (SDL_GetModState() & KMOD_SHIFT) != 0;

                if (ev.button.button == SDL_BUTTON_LEFT) {
                    const CellId hit = pickCell(mpos, 0.16f);
                    if (shiftHeld) {
                        if (hit != INVALID_CELL) {
                            connectSourceCell = hit;
                            selectedCell = hit;
                            draftStart = snap.cells[hit].pos;
                            draftCurrent = mpos;
                        }
                    } else {
                        if (hit != INVALID_CELL) {
                            draggedCell = hit;
                            selectedCell = hit;
                            desiredRadius = snap.cells[hit].radius;
                            rt.cmdQueue.push(Command{CommandType::MoveCell, draggedCell, INVALID_CELL, 0, 0.0f, mpos});
                        }
                    }
                } else if (ev.button.button == SDL_BUTTON_MIDDLE) {
                    const CellId hit = pickCell(mpos, 0.14f);
                    if (shiftHeld) {
                        if (hit != INVALID_CELL) {
                            rt.cmdQueue.push(Command{CommandType::DisconnectCells, hit, INVALID_CELL, 0, 0.0f, {}});
                            std::printf("Alle Verbindungen an Zelle %u geloest\n", static_cast<unsigned>(hit));
                        }
                    } else if (hit != INVALID_CELL) {
                        rt.cmdQueue.push(Command{CommandType::RemoveCell, hit, INVALID_CELL, 0, 0.0f, {}});
                        if (selectedCell == hit) selectedCell = INVALID_CELL;
                        if (draggedCell == hit) draggedCell = INVALID_CELL;
                        std::printf("Zelle %u per Mittelklick entfernt\n", static_cast<unsigned>(hit));
                    }
                } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                    const std::uint8_t idx = spawnCounter++;
                    if ((idx % 3u) == 2u) {
                        rt.cmdQueue.push(Command{CommandType::SpawnPulseCell, INVALID_CELL, INVALID_CELL, idx, 2.2f, mpos});
                    } else {
                        rt.cmdQueue.push(Command{CommandType::SpawnSoundCell, INVALID_CELL, INVALID_CELL, idx, 0.11f, mpos});
                    }
                }
            } else if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) {
                if (connectSourceCell != INVALID_CELL) {
                    const Vec2 mpos = toNormPos(ev.button.x, ev.button.y);
                    const CellId targetHit = pickCell(mpos, 0.16f);
                    if (targetHit != INVALID_CELL && targetHit != connectSourceCell) {
                        rt.cmdQueue.push(Command{CommandType::ConnectCells, connectSourceCell, targetHit, 0, 0.65f, {}});
                        std::printf("Verbunden: Zelle %u -> Zelle %u\n",
                                    static_cast<unsigned>(connectSourceCell), static_cast<unsigned>(targetHit));
                    }
                    connectSourceCell = INVALID_CELL;
                }
                draggedCell = INVALID_CELL;
            } else if (ev.type == SDL_MOUSEMOTION) {
                const Vec2 mpos = toNormPos(ev.motion.x, ev.motion.y);
                if (connectSourceCell != INVALID_CELL) {
                    draftCurrent = mpos;
                } else if ((ev.motion.state & SDL_BUTTON_LMASK) && draggedCell != INVALID_CELL) {
                    rt.cmdQueue.push(Command{CommandType::MoveCell, draggedCell, INVALID_CELL, 0, 0.0f, mpos});
                }
            }
        }

        rt.snapshotBuf.readLatest(snap, seenGen);

        std::array<float, MAX_CELLS * 4> cGeom {};
        std::array<float, MAX_CELLS * 4> cState {};
        std::array<GLint, MAX_CELLS> cPal {};
        int activeCellCount = 0;

        for (std::size_t i = 0; i < MAX_CELLS; ++i) {
            const auto& c = snap.cells[i];
            if (!c.active) continue;
            cGeom[i * 4 + 0] = c.pos.x;
            cGeom[i * 4 + 1] = c.pos.y;
            cGeom[i * 4 + 2] = c.radius;
            cGeom[i * 4 + 3] = (c.kind == CellKind::Sound) ? 0.0f : 1.0f;

            cState[i * 4 + 0] = c.envValue;
            cState[i * 4 + 1] = c.rmsLevel;
            cState[i * 4 + 2] = c.pulsePhase;
            cState[i * 4 + 3] = c.triggerFlash;

            cPal[i] = static_cast<GLint>(c.paletteIndex);
            activeCellCount = static_cast<int>(i) + 1;
        }

        std::array<GLint, MAX_CONNECTIONS * 4> connMeta {};
        std::array<float, MAX_CONNECTIONS> connAct {};
        int activeConnCount = 0;

        for (std::size_t i = 0; i < MAX_CONNECTIONS; ++i) {
            const auto& conn = snap.connections[i];
            if (!conn.active) continue;
            connMeta[i * 4 + 0] = static_cast<GLint>(conn.source);
            connMeta[i * 4 + 1] = static_cast<GLint>(conn.target);
            connMeta[i * 4 + 2] = static_cast<GLint>(conn.mode);
            connMeta[i * 4 + 3] = 1;
            connAct[i] = conn.activity;
            activeConnCount = static_cast<int>(i) + 1;
        }

        for (std::size_t p = 0; p < snap.proximityCount && activeConnCount < static_cast<int>(MAX_CONNECTIONS); ++p) {
            const auto& pl = snap.proximityLinks[p];
            if (!pl.active) continue;
            const int slot = activeConnCount++;
            connMeta[slot * 4 + 0] = static_cast<GLint>(pl.source);
            connMeta[slot * 4 + 1] = static_cast<GLint>(pl.target);
            connMeta[slot * 4 + 2] = static_cast<GLint>(pl.mode);
            connMeta[slot * 4 + 3] = 2;
            connAct[slot] = std::clamp(pl.strength, 0.15f, 1.0f);
        }

        const float elapsedSec = static_cast<float>(
            static_cast<double>(SDL_GetPerformanceCounter() - startTicks) / perfFreq);

        const int draftActive = (connectSourceCell != INVALID_CELL) ? 1 : 0;

        glViewport(0, 0, w, h);
        gl.UseProgram(prog);
        gl.BindVertexArray(vao);

        gl.Uniform2f(locRes, static_cast<float>(w), static_cast<float>(h));
        gl.Uniform1f(locTime, elapsedSec);
        gl.Uniform1f(locMaster, snap.masterRms * 4.0f);
        gl.Uniform1i(locDraftAct, draftActive);
        if (locDraftLine >= 0) {
            const float dArr[4] = {draftStart.x, draftStart.y, draftCurrent.x, draftCurrent.y};
            gl.Uniform4fv(locDraftLine, 1, dArr);
        }

        gl.Uniform1i(locCCount, activeCellCount);
        gl.Uniform4fv(locCGeom, MAX_CELLS, cGeom.data());
        gl.Uniform4fv(locCState, MAX_CELLS, cState.data());
        gl.Uniform1iv(locCPal, MAX_CELLS, cPal.data());

        gl.Uniform1i(locConnCnt, activeConnCount);
        gl.Uniform4iv(locConnMeta, MAX_CONNECTIONS, connMeta.data());
        gl.Uniform1fv(locConnAct, MAX_CONNECTIONS, connAct.data());

        glDrawArrays(GL_TRIANGLES, 0, 3);
        SDL_GL_SwapWindow(win);
    }

    if (audioDev != 0) {
        SDL_CloseAudioDevice(audioDev);
    }
    gl.DeleteProgram(prog);
    gl.DeleteVertexArrays(1, &vao);
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
