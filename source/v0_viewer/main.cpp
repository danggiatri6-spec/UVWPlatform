#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <memory>
#include <string>
#include <vector>
#include <utility>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>
#include <uvw/runtime/avatar/AnimationGraph.hpp>
#include <uvw/runtime/avatar/AnimationGraphPlayer.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>
#include <uvw/import/GlbVrmImporter.hpp>
#include <uvw/import/AvatarAssetBuilder.hpp>
#include <uvw/runtime/avatar/SkinPackage.hpp>

#include "MpFb2Preview.hpp"

#include "V0ProxyAvatar.hpp"

namespace {

using namespace uvw::avatar;
using namespace uvw::asset;
using namespace uvw::runtime::avatar;
using Clock = std::chrono::steady_clock;

struct ViewerState {
    bool running = true;
    bool motionMode = false; // false = T-Pose, true = Animated Motion
    bool showRig = true;
    int selectedJointIndex = 0;
    int selectedMorphIndex = 0;
    float yawDeg = 22.0f;
    float pitchDeg = 12.0f;
    float distance = 2.65f;
    bool dragging = false;
    POINT lastMouse{};
    int width = 1280;
    int height = 720;
    bool toggleRequested = false;
    bool importedAsset = false;
    int morphSelectionDelta = 0;
    float morphWeightDelta = 0.0f;
};

int gJointCount = 19;
uvw::v0::MpFb2Preview gMpFb2Preview;

ViewerState gState;
GLuint gFontBase = 0;

using uvw::v0::createProxyHumanoidAsset;
using uvw::v0::createWalkAndWaveClip;

void setPerspective(float fovYDeg, float aspect, float zNear, float zFar) {
    const float f = 1.0f / std::tan(glm::radians(fovYDeg) * 0.5f);
    float m[16] = {
        f / aspect, 0, 0, 0,
        0, f, 0, 0,
        0, 0, (zFar + zNear) / (zNear - zFar), -1,
        0, 0, (2.0f * zFar * zNear) / (zNear - zFar), 0
    };
    glLoadMatrixf(m);
}

void drawText2D(int x, int y, const std::string& text) {
    if (!gFontBase || text.empty()) return;
    glRasterPos2i(x, y);
    glListBase(gFontBase);
    glCallLists(static_cast<GLsizei>(text.size()), GL_UNSIGNED_BYTE, text.data());
}

bool saveBmp(const std::string& path, int w, int h, const std::vector<std::uint8_t>& rgb) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    const std::uint32_t rowBytes = static_cast<std::uint32_t>(((w * 3 + 3) / 4) * 4);
    const std::uint32_t imgBytes = rowBytes * static_cast<std::uint32_t>(h);
    const std::uint32_t fileBytes = 54 + imgBytes;

    std::uint8_t hdr[54] = {};
    hdr[0] = 'B'; hdr[1] = 'M';
    std::memcpy(hdr + 2, &fileBytes, 4);
    hdr[10] = 54;
    hdr[14] = 40;
    std::memcpy(hdr + 18, &w, 4);
    std::memcpy(hdr + 22, &h, 4);
    hdr[26] = 1;
    hdr[28] = 24;
    std::memcpy(hdr + 34, &imgBytes, 4);
    out.write(reinterpret_cast<const char*>(hdr), 54);

    std::vector<std::uint8_t> row(rowBytes, 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::size_t idx = static_cast<std::size_t>(y * w + x) * 3;
            row[static_cast<std::size_t>(x) * 3 + 0] = rgb[idx + 2];
            row[static_cast<std::size_t>(x) * 3 + 1] = rgb[idx + 1];
            row[static_cast<std::size_t>(x) * 3 + 2] = rgb[idx + 0];
        }
        out.write(reinterpret_cast<const char*>(row.data()), rowBytes);
        if (!out) return false;
    }
    out.flush();
    return out.good();
}

bool captureBackbufferBmp(HWND hwnd, const std::string& path) {
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) return false;
    const int cw = rc.right - rc.left;
    const int ch = rc.bottom - rc.top;
    if (cw <= 0 || ch <= 0) return false;

    glFinish();
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    std::vector<std::uint8_t> rgb(static_cast<std::size_t>(cw) * static_cast<std::size_t>(ch) * 3);
    glReadPixels(0, 0, cw, ch, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    if (glGetError() != GL_NO_ERROR) return false;
    return saveBmp(path, cw, ch, rgb);
}

void logEvent(std::ofstream& logFile, const char* eventName) {
    std::string line = std::string("[v0_viewer] ") + eventName + "\n";
    OutputDebugStringA(line.c_str());
    if (logFile.is_open()) {
        logFile << line;
        logFile.flush();
    }
}

bool resolveSkinPackageUri(std::string& uri, const std::filesystem::path& packageDirectory,
                           std::string& errorOut) {
    if (uri.empty() || uri.find("://") != std::string::npos) return true;
    std::filesystem::path resourcePath = std::filesystem::u8path(uri);
    if (resourcePath.is_relative()) resourcePath = packageDirectory / resourcePath;
    std::error_code ec;
    resourcePath = std::filesystem::absolute(resourcePath, ec).lexically_normal();
    if (ec || !std::filesystem::is_regular_file(resourcePath, ec) || ec) {
        errorOut = "SkinPackage image resource does not exist: " + uri;
        return false;
    }
    const auto utf8 = resourcePath.u8string();
    uri.assign(reinterpret_cast<const char*>(utf8.data()), utf8.size());
    return true;
}

bool resolveSkinPackagePaths(SkinPackageManifest& skin,
                             const std::filesystem::path& packageFile,
                             std::string& errorOut) {
    std::error_code directoryError;
    const auto directory = packageFile.has_parent_path()
        ? std::filesystem::absolute(packageFile.parent_path(), directoryError).lexically_normal()
        : std::filesystem::current_path(directoryError);
    if (directoryError) {
        errorOut = "Failed to resolve SkinPackage directory: " + directoryError.message();
        return false;
    }
    const auto resolveZone = [&](std::optional<SkinZoneSpec>& zone) {
        if (!zone) return true;
        return resolveSkinPackageUri(zone->baseColorUri, directory, errorOut) &&
               resolveSkinPackageUri(zone->normalUri, directory, errorOut) &&
               resolveSkinPackageUri(zone->metallicRoughnessUri, directory, errorOut);
    };
    return resolveZone(skin.headSkin) && resolveZone(skin.bodySkin);
}

void renderFrame(
    const AvatarInstance& avatar,
    const AnimationGraphPlayer& player,
    double fps,
    std::vector<glm::vec3>& skinnedPos,
    std::vector<glm::vec3>& skinnedNorm) {

    const auto& asset = *avatar.asset();
    const auto& modelMats = avatar.poseState().poseBuffer().modelMatrices();
    if (!gState.importedAsset) {
        const auto& mesh = asset.meshes[0];
        const auto& skin = asset.skinning[0];
        const auto& skinMats = avatar.poseState().poseBuffer().skinMatrices();
        uvw::v0::computeCpuSkinning(mesh, skin, skinMats, skinnedPos, skinnedNorm);
    }

    glViewport(0, 0, gState.width, gState.height);
    glClearColor(0.11f, 0.13f, 0.16f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    setPerspective(45.0f, static_cast<float>(gState.width) / std::max(1, gState.height), 0.05f, 50.0f);

    glMatrixMode(GL_MODELVIEW);
    const float yaw = glm::radians(gState.yawDeg);
    const float pitch = glm::radians(gState.pitchDeg);
    const glm::vec3 target(0.0f, 0.92f, 0.0f);
    const glm::vec3 eye = target + glm::vec3(
        gState.distance * std::cos(pitch) * std::sin(yaw),
        gState.distance * std::sin(pitch),
        gState.distance * std::cos(pitch) * std::cos(yaw));
    const glm::mat4 view = glm::lookAt(eye, target, glm::vec3(0, 1, 0));
    glLoadMatrixf(&view[0][0]);

    // Ground grid
    glDisable(GL_LIGHTING);
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (int i = -6; i <= 6; ++i) {
        const float f = static_cast<float>(i) * 0.5f;
        glColor3f(i == 0 ? 0.35f : 0.22f, i == 0 ? 0.38f : 0.24f, i == 0 ? 0.44f : 0.28f);
        glVertex3f(f, 0.0f, -3.0f); glVertex3f(f, 0.0f, 3.0f);
        glVertex3f(-3.0f, 0.0f, f); glVertex3f(3.0f, 0.0f, f);
    }
    glEnd();

    // Gray Proxy Humanoid Mesh
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    const float lPos[4] = {2.0f, 3.5f, 3.0f, 1.0f};
    const float lAmb[4] = {0.35f, 0.35f, 0.38f, 1.0f};
    const float lDif[4] = {0.85f, 0.85f, 0.82f, 1.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, lPos);
    glLightfv(GL_LIGHT0, GL_AMBIENT, lAmb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lDif);

    if (gState.importedAsset) {
        gMpFb2Preview.draw(asset, avatar);
    } else {
        const auto& mesh = asset.meshes[0];
        glColor3f(0.68f, 0.70f, 0.73f);
        glBegin(GL_TRIANGLES);
        for (std::size_t ii = 0; ii + 2 < mesh.indices.size(); ii += 3) {
            for (int k = 0; k < 3; ++k) {
                const std::uint32_t idx = mesh.indices[ii + static_cast<std::size_t>(k)];
                glNormal3fv(&skinnedNorm[idx].x);
                glVertex3fv(&skinnedPos[idx].x);
            }
        }
        glEnd();
    }

    // Canonical Rig overlay (drawn on top with depth disabled so bones are clearly visible)
    if (gState.showRig && modelMats.size() >= asset.deformSkeleton.jointCount()) {
        glDisable(GL_LIGHTING);
        glDisable(GL_DEPTH_TEST);
        glLineWidth(2.5f);
        glBegin(GL_LINES);
        for (std::size_t i = 0; i < asset.deformSkeleton.jointCount(); ++i) {
            const auto& j = asset.deformSkeleton.joint(static_cast<JointIndex>(i));
            if (j.parentIndex != kInvalidJointIndex) {
                const glm::vec3 pA = glm::vec3(modelMats[static_cast<std::size_t>(j.parentIndex)][3]);
                const glm::vec3 pB = glm::vec3(modelMats[i][3]);
                glColor3f(0.25f, 0.85f, 0.95f);
                glVertex3fv(&pA.x);
                glVertex3fv(&pB.x);
            }
        }
        glEnd();

        glPointSize(7.0f);
        glBegin(GL_POINTS);
        for (std::size_t i = 0; i < asset.deformSkeleton.jointCount(); ++i) {
            const bool sel = static_cast<int>(i) == gState.selectedJointIndex;
            if (sel) glColor3f(1.0f, 0.85f, 0.15f);
            else glColor3f(0.95f, 0.35f, 0.30f);
            const glm::vec3 pt = glm::vec3(modelMats[i][3]);
            glVertex3fv(&pt.x);
        }
        glEnd();
        glEnable(GL_DEPTH_TEST);
    }

    // 2D HUD Overlay
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, gState.width, 0, gState.height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    char buf[256];
    const bool hasSkeleton = asset.deformSkeleton.jointCount() > 0 &&
        static_cast<std::size_t>(gState.selectedJointIndex) < asset.deformSkeleton.jointCount() &&
        static_cast<std::size_t>(gState.selectedJointIndex) < modelMats.size();
    const std::string selectedJointName = hasSkeleton
        ? asset.deformSkeleton.joint(static_cast<JointIndex>(gState.selectedJointIndex)).name : "None";
    const BoneID selBoneId = hasSkeleton
        ? asset.canonicalRig.findBone(static_cast<JointIndex>(gState.selectedJointIndex)) : kInvalidBoneID;
    const glm::vec3 selPos = hasSkeleton
        ? glm::vec3(modelMats[static_cast<std::size_t>(gState.selectedJointIndex)][3]) : glm::vec3(0.0f);

    glColor3f(0.92f, 0.95f, 1.0f);
    drawText2D(18, gState.height - 26, gState.importedAsset
        ? "UVW V0 Avatar Viewer (MPFB2 Native Asset Preview)"
        : "UVW V0 Avatar Viewer (Canonical Rig + Proxy Mesh)");
    std::snprintf(buf, sizeof(buf), "FPS: %.1f  |  Mode: %s  (Press SPACE to toggle T-Pose / Motion)",
                  fps, gState.motionMode ? "MOTION (WalkAndWave)" : "T-POSE (BindPose)");
    glColor3f(0.45f, 0.95f, 0.65f);
    drawText2D(18, gState.height - 50, buf);

    std::snprintf(buf, sizeof(buf), "Runtime: AvatarInstance=%s  GraphPlayer=%s  Time=%.2fs / %.2fs",
                  avatar.isReady() ? "Ready" : "NotReady",
                  player.isPlaying() ? "Playing" : "Stopped",
                  player.currentTime(),
                  player.duration());
    glColor3f(0.85f, 0.88f, 0.94f);
    drawText2D(18, gState.height - 74, buf);

    std::snprintf(buf, sizeof(buf), "Selected Bone [%d]: %s (BoneID=%u)  Pos=(%.2f, %.2f, %.2f)  [N: next bone, R: Rig]",
                  gState.selectedJointIndex, selectedJointName.c_str(), static_cast<unsigned>(selBoneId),
                  selPos.x, selPos.y, selPos.z);
    glColor3f(1.0f, 0.86f, 0.30f);
    drawText2D(18, gState.height - 98, buf);
    if (gState.importedAsset) {
        const auto& morphEntries = avatar.morphState().morphEntries();
        if (!morphEntries.empty()) {
            const int selected = std::clamp(gState.selectedMorphIndex, 0, static_cast<int>(morphEntries.size()) - 1);
            const auto& morph = morphEntries[static_cast<std::size_t>(selected)];
            std::snprintf(buf, sizeof(buf), "Morph [%d/%zu]: %s = %.2f  [ ,/. select  -/= adjust ]",
                          selected + 1, morphEntries.size(), morph.morphId.c_str(), morph.weight);
            glColor3f(0.60f, 0.88f, 1.0f);
            drawText2D(18, gState.height - 122, buf);
        }
    }

    // Right panel: Canonical Bone Names list
    glColor3f(0.75f, 0.82f, 0.90f);
    drawText2D(gState.width - 240, gState.height - 26, "Avatar Skeleton Joints:");
    for (std::size_t i = 0; i < asset.deformSkeleton.jointCount(); ++i) {
        const bool sel = static_cast<int>(i) == gState.selectedJointIndex;
        if (sel) glColor3f(1.0f, 0.86f, 0.25f);
        else glColor3f(0.70f, 0.74f, 0.80f);
        std::snprintf(buf, sizeof(buf), "%s[%02zu] %s", sel ? "> " : "  ", i,
                      asset.deformSkeleton.joint(static_cast<JointIndex>(i)).name.c_str());
        drawText2D(gState.width - 240, gState.height - 48 - static_cast<int>(i) * 18, buf);
    }
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CLOSE:
        gState.running = false;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_SIZE:
        gState.width = std::max<int>(1, LOWORD(lp));
        gState.height = std::max<int>(1, HIWORD(lp));
        return 0;
    case WM_LBUTTONDOWN:
        gState.dragging = true;
        gState.lastMouse = {LOWORD(lp), HIWORD(lp)};
        SetCapture(hwnd);
        return 0;
    case WM_LBUTTONUP:
        gState.dragging = false;
        ReleaseCapture();
        return 0;
    case WM_MOUSEMOVE:
        if (gState.dragging) {
            const int dx = static_cast<short>(LOWORD(lp)) - gState.lastMouse.x;
            const int dy = static_cast<short>(HIWORD(lp)) - gState.lastMouse.y;
            gState.yawDeg += static_cast<float>(dx) * 0.45f;
            gState.pitchDeg = std::clamp(gState.pitchDeg + static_cast<float>(dy) * 0.35f, -60.0f, 75.0f);
            gState.lastMouse = {static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
        }
        return 0;
    case WM_MOUSEWHEEL:
        gState.distance = std::clamp(
            gState.distance - static_cast<float>(GET_WHEEL_DELTA_WPARAM(wp)) * 0.002f, 1.0f, 8.0f);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            gState.running = false;
            PostQuitMessage(0);
        } else if (wp == VK_SPACE) {
            if (!gState.importedAsset) gState.toggleRequested = true;
        } else if (wp == 'T') {
            if (!gState.importedAsset && gState.motionMode) gState.toggleRequested = true;
        } else if (wp == 'M') {
            if (!gState.importedAsset && !gState.motionMode) gState.toggleRequested = true;
        } else if (wp == 'R') {
            gState.showRig = !gState.showRig;
        } else if (wp == 'N' || wp == VK_DOWN) {
            gState.selectedJointIndex = (gState.selectedJointIndex + 1) % std::max(1, gJointCount);
        } else if (wp == VK_UP) {
            gState.selectedJointIndex = (gState.selectedJointIndex + std::max(1, gJointCount) - 1) % std::max(1, gJointCount);
        } else if (wp == VK_LEFT) {
            gState.yawDeg -= 6.0f;
        } else if (wp == VK_RIGHT) {
            gState.yawDeg += 6.0f;
        } else if (gState.importedAsset && wp == VK_OEM_COMMA) {
            gState.morphSelectionDelta = -1;
        } else if (gState.importedAsset && wp == VK_OEM_PERIOD) {
            gState.morphSelectionDelta = 1;
        } else if (gState.importedAsset && wp == VK_OEM_MINUS) {
            gState.morphWeightDelta = -0.05f;
        } else if (gState.importedAsset && wp == VK_OEM_PLUS) {
            gState.morphWeightDelta = 0.05f;
        }
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR cmdLine, int showCmd) {
    std::vector<std::string> commandTokens;
    if (cmdLine) {
        const char* p = cmdLine;
        while (*p) {
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
            if (!*p) break;
            std::string token;
            bool quoted = false;
            while (*p) {
                if (*p == '"') {
                    quoted = !quoted;
                    ++p;
                    continue;
                }
                if (!quoted && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) break;
                token.push_back(*p++);
            }
            if (*p) ++p;
            if (!token.empty()) commandTokens.push_back(std::move(token));
        }
    }
    bool invalidCommandLine = false;
    const auto readArguments = [&commandTokens, &invalidCommandLine](const char* key) {
        std::vector<std::string> values;
        if (!key || !*key) return values;
        const std::string prefix = std::string(key) + "=";
        for (std::size_t i = 0; i < commandTokens.size(); ++i) {
            if (commandTokens[i] == key) {
                if (i + 1 < commandTokens.size() &&
                    commandTokens[i + 1].rfind("--", 0) != 0) {
                    values.push_back(commandTokens[++i]);
                } else {
                    invalidCommandLine = true;
                }
            } else if (commandTokens[i].rfind(prefix, 0) == 0) {
                values.push_back(commandTokens[i].substr(prefix.size()));
            }
        }
        return values;
    };
    const auto readArgument = [&readArguments](const char* key) {
        const auto values = readArguments(key);
        return values.empty() ? std::string{} : values.front();
    };
    const std::string captureDirArg = readArgument("--capture-dir");
    const std::string captureDir = captureDirArg.empty() ? readArgument("--verify-screenshots") : captureDirArg;
    const std::string glbPath = readArgument("--glb");
    const std::string skinPackagePath = readArgument("--skin-package");
    const std::vector<std::string> mhcloPaths = readArguments("--mhclo");
    const std::string clothingRigType = readArgument("--rig-type");
    const std::string bodyMeshIndexText = readArgument("--body-mesh-index");
    const std::vector<std::string> clothingMeshIndexTexts = readArguments("--clothing-mesh-index");
    const std::vector<std::string> clothingItemIds = readArguments("--clothing-item-id");
    if (invalidCommandLine) return 12;
    if (!skinPackagePath.empty() && glbPath.empty()) return 11;
    if (!clothingMeshIndexTexts.empty() && mhcloPaths.empty()) return 12;

    std::ofstream logFile;
    if (!captureDir.empty()) {
        std::error_code directoryError;
        std::filesystem::create_directories(captureDir, directoryError);
        if (directoryError) return 10;
        logFile.open(captureDir + "\\v0_viewer_run.log", std::ios::trunc);
        if (!logFile.is_open()) return 10;
    }

    WNDCLASSA wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "UVW_V0_VIEWER_WND";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowA(
        "UVW_V0_VIEWER_WND",
        "UVW V0 Avatar Viewer",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, gState.width, gState.height,
        nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, showCmd);
    UpdateWindow(hwnd);
    logEvent(logFile, "WindowCreated");

    HDC hdc = GetDC(hwnd);
    if (!hdc) return 3;
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 24;
    pfd.cDepthBits = 24;
    const int pf = ChoosePixelFormat(hdc, &pfd);
    if (pf == 0 || !SetPixelFormat(hdc, pf, &pfd)) {
        ReleaseDC(hwnd, hdc);
        return 3;
    }
    HGLRC hglrc = wglCreateContext(hdc);
    if (!hglrc || !wglMakeCurrent(hdc, hglrc)) {
        if (hglrc) wglDeleteContext(hglrc);
        ReleaseDC(hwnd, hdc);
        return 3;
    }
    logEvent(logFile, "OpenGLContextCreated");

    HFONT font = CreateFontA(
        -16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
    SelectObject(hdc, font);
    gFontBase = glGenLists(256);
    wglUseFontBitmapsA(hdc, 0, 256, gFontBase);

    std::shared_ptr<const AvatarAsset> viewerAsset;
    if (!mhcloPaths.empty() && glbPath.empty()) {
        if (logFile.is_open()) logFile << "MHCLO loading requires a base --glb avatar.\n";
        return 8;
    }
    if (!glbPath.empty()) {
        uvw::import::GlbVrmImporter importer;
        const auto imported = importer.importFromFile(glbPath);
        if (!imported.success || !imported.asset) {
            logEvent(logFile, "MpFb2GlbImportFailed");
            for (const auto& diagnostic : imported.diagnostics) {
                if (logFile.is_open()) logFile << diagnostic.code << ": " << diagnostic.message << "\n";
            }
            return 6;
        }
        viewerAsset = imported.asset;
        if (!mhcloPaths.empty()) {
            if (clothingRigType.empty() || bodyMeshIndexText.empty()) {
                if (logFile.is_open()) logFile << "MHCLO requires --rig-type and --body-mesh-index.\n";
                return 8;
            }
            if (!clothingItemIds.empty() && clothingItemIds.size() != mhcloPaths.size()) {
                if (logFile.is_open()) logFile << "Supply either no --clothing-item-id values or one for every --mhclo.\n";
                return 8;
            }
            if (!clothingMeshIndexTexts.empty() && clothingMeshIndexTexts.size() != mhcloPaths.size()) {
                if (logFile.is_open()) logFile << "Supply either no --clothing-mesh-index values or one for every --mhclo.\n";
                return 8;
            }
            const auto parseMeshIndex = [](const std::string& text, std::uint32_t& value) {
                try {
                    std::size_t consumed = 0;
                    const unsigned long parsed = std::stoul(text, &consumed);
                    if (consumed != text.size() ||
                        parsed > static_cast<unsigned long>(std::numeric_limits<std::uint32_t>::max())) return false;
                    value = static_cast<std::uint32_t>(parsed);
                    return true;
                } catch (...) {
                    return false;
                }
            };
            std::uint32_t bodyMeshIndex = 0;
            if (!parseMeshIndex(bodyMeshIndexText, bodyMeshIndex)) {
                if (logFile.is_open()) logFile << "Invalid --body-mesh-index value.\n";
                return 8;
            }

            uvw::import::AvatarAssetBuilder builder(*imported.asset);
            for (std::size_t clothingIndex = 0; clothingIndex < mhcloPaths.size(); ++clothingIndex) {
                const auto& clothingPath = mhcloPaths[clothingIndex];
                const std::string itemId = clothingItemIds.empty()
                    ? std::filesystem::path(clothingPath).stem().string()
                    : clothingItemIds[clothingIndex];
                std::uint32_t clothingMeshIndex = 0;
                std::string clothingError;
                bool clothingLoaded = false;
                if (!clothingMeshIndexTexts.empty()) {
                    if (!parseMeshIndex(clothingMeshIndexTexts[clothingIndex], clothingMeshIndex)) {
                        if (logFile.is_open()) logFile << "Invalid --clothing-mesh-index value for item=" << itemId << "\n";
                        return 8;
                    }
                    clothingLoaded = builder.addMhcloClothingBindingFromFiles(
                        clothingPath, clothingRigType, clothingMeshIndex, bodyMeshIndex,
                        itemId, &clothingError);
                } else {
                    clothingLoaded = builder.addMhcloClothingAssetFromFiles(
                        clothingPath, clothingRigType, bodyMeshIndex, itemId,
                        &clothingMeshIndex, &clothingError);
                }
                if (!clothingLoaded) {
                    if (logFile.is_open()) logFile << "MHCLOImportFailed: item=" << itemId << " " << clothingError << "\n";
                    logEvent(logFile, "MHCLOImportFailed");
                    return 8;
                }
                if (logFile.is_open()) {
                    logFile << "MHCLO clothing binding loaded: item=" << itemId
                            << " clothingMeshIndex=" << clothingMeshIndex
                            << " bodyMeshIndex=" << bodyMeshIndex
                            << (clothingMeshIndexTexts.empty() ? " (companion OBJ imported)" : " (existing GLB mesh bound)")
                            << "\n";
                }
                logEvent(logFile, "MHCLOClothingLoaded");
            }
            const auto extended = builder.build();
            if (!extended.success || !extended.asset) {
                if (logFile.is_open()) {
                    for (const auto& diagnostic : extended.diagnostics)
                        logFile << diagnostic.code << ": " << diagnostic.message << "\n";
                }
                logEvent(logFile, "MHCLOAssetBuildFailed");
                return 9;
            }
            viewerAsset = extended.asset;
        }
        gState.importedAsset = true;
        gState.motionMode = false;
        logEvent(logFile, "MpFb2GlbImportSucceeded");
    } else {
        viewerAsset = createProxyHumanoidAsset();
        gState.importedAsset = false;
    }

    std::string err;
    AvatarInstance avatar = AvatarInstance::create(viewerAsset, &err);
    if (!avatar.isReady()) {
        if (logFile.is_open()) logFile << "AvatarInstanceCreateFailed: " << err << "\n";
        return 2;
    }
    gJointCount = static_cast<int>(viewerAsset->deformSkeleton.jointCount());
    if (gJointCount <= 0) gJointCount = 1;
    gState.selectedJointIndex = std::clamp(gState.selectedJointIndex, 0, gJointCount - 1);
    if (avatar.poseState().isInitialized()) {
        avatar.poseState().evaluateModelPose();
        avatar.poseState().computeSkinMatrices();
    }
    if (gState.importedAsset) {
        if (!skinPackagePath.empty()) {
            uvw::runtime::avatar::SkinPackageManifest skinPackage;
            std::string skinError;
            if (!uvw::runtime::avatar::loadSkinPackageFromFile(skinPackagePath, skinPackage, &skinError) ||
                !resolveSkinPackagePaths(skinPackage, std::filesystem::u8path(skinPackagePath), skinError) ||
                !uvw::runtime::avatar::applySkinPackage(skinPackage, avatar, &skinError)) {
                if (logFile.is_open()) logFile << "SkinPackageApplyFailed: " << skinError << "\n";
                return 7;
            }
            logEvent(logFile, "SkinPackageApplied");
        }
        std::string previewMessage;
        if (!gMpFb2Preview.initialize(*viewerAsset, avatar, previewMessage)) {
            if (logFile.is_open()) logFile << "PreviewInitFailed: " << previewMessage << "\n";
            return 8;
        }
        if (logFile.is_open()) logFile << previewMessage << "\n";
        if (logFile.is_open()) {
            logFile << "GLB Meshes: " << viewerAsset->meshes.size()
                    << " Materials: " << viewerAsset->materials.size()
                    << " MorphTargets: " << viewerAsset->morphTargets.size()
                    << " Joints: " << viewerAsset->deformSkeleton.jointCount() << "\n";
            for (std::size_t i = 0; i < viewerAsset->meshes.size(); ++i) {
                const auto& mesh = viewerAsset->meshes[i];
                logFile << "Mesh[" << i << "] " << mesh.name
                        << " vertices=" << mesh.vertexCount()
                        << " indices=" << mesh.indices.size()
                        << " sourceTopology=" << (mesh.sourceTopologyId.empty() ? "<none>" : mesh.sourceTopologyId)
                        << " sourceTopologyVersion=" << (mesh.sourceTopologyVersion.empty() ? "<none>" : mesh.sourceTopologyVersion)
                        << " sourceVertexCount=" << mesh.sourceVertexCount
                        << " sourceMapEntries=" << mesh.sourceVertexIndices.size()
                        << "\n";
                for (const auto& range : mesh.submeshes) {
                    logFile << "  Submesh materialIndex=" << range.materialIndex;
                    if (range.materialIndex < viewerAsset->materials.size()) {
                        const auto& material = viewerAsset->materials[range.materialIndex];
                        logFile << " materialName=" << material.name
                                << " semanticRole=" << static_cast<unsigned int>(material.semanticRole);
                    } else {
                        logFile << " materialName=<out-of-range>";
                    }
                    logFile << " indexOffset=" << range.indexOffset
                            << " indexCount=" << range.indexCount << "\n";
                }
            }
        }
    }

    auto clip = createWalkAndWaveClip();
    AnimationGraph graph;
    graph.nodes = {
        AnimationGraphNode{1, AnimationGraphNodeKind::Clip, 0, 0, 0, 0.0f},
        AnimationGraphNode{2, AnimationGraphNodeKind::Output, 0, 1, 0, 0.0f}
    };
    graph.outputNode = 2;

    AnimationGraphPlayer player;
    player.setGraph(graph, {clip}, true);

    std::vector<glm::vec3> skinnedPos, skinnedNorm;
    const auto startTime = Clock::now();
    auto prevTime = startTime;
    double fps = 60.0;
    int frameCounter = 0;
    int exitCode = 0;
    constexpr int kMaxVerifyRuntimeMs = 10000;

    MSG msg{};
    while (gState.running) {
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        const auto now = Clock::now();
        if (!captureDir.empty()) {
            const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();
            if (elapsedMs > kMaxVerifyRuntimeMs) {
                logEvent(logFile, "VerifyTimeout");
                exitCode = 5;
                gState.running = false;
                break;
            }
        }
        if (gState.importedAsset) {
            const auto& morphEntries = avatar.morphState().morphEntries();
            if (!morphEntries.empty() && gState.morphSelectionDelta != 0) {
                const int count = static_cast<int>(morphEntries.size());
                gState.selectedMorphIndex = (gState.selectedMorphIndex + gState.morphSelectionDelta + count) % count;
                gState.morphSelectionDelta = 0;
            }
            if (!morphEntries.empty() && gState.morphWeightDelta != 0.0f) {
                const auto& selected = morphEntries[static_cast<std::size_t>(
                    std::clamp(gState.selectedMorphIndex, 0, static_cast<int>(morphEntries.size()) - 1))];
                avatar.morphState().setMorphWeight(selected.morphId, selected.weight + gState.morphWeightDelta);
                gState.morphWeightDelta = 0.0f;
            }
        }

        const float dt = std::clamp(std::chrono::duration<float>(now - prevTime).count(), 0.0001f, 0.1f);
        prevTime = now;
        fps = fps * 0.9 + (1.0 / std::max(dt, 0.001f)) * 0.1;

        if (gState.toggleRequested) {
            gState.toggleRequested = false;
            gState.motionMode = !gState.motionMode;
            if (gState.motionMode) {
                player.play();
            } else {
                player.stop();
                avatar.poseState().resetToBindPose();
                avatar.poseState().evaluateModelPose();
                avatar.poseState().computeSkinMatrices();
            }
        }

        if (gState.motionMode && !gState.importedAsset) {
            player.update(dt, avatar);
        }

        renderFrame(avatar, player, fps, skinnedPos, skinnedNorm);

        if (frameCounter == 0) {
            logEvent(logFile, "FirstFrameRendered");
        }

        if (!captureDir.empty()) {
            ++frameCounter;
            if (frameCounter == 5) {
                logEvent(logFile, "TposeCaptureStarted");
                if (!captureBackbufferBmp(hwnd, captureDir + "\\v0_tpose.bmp")) {
                    exitCode = 4;
                    gState.running = false;
                } else {
                    logEvent(logFile, "TposeCaptureCompleted");
                    if (!gState.importedAsset) {
                        gState.motionMode = true;
                        player.play();
                        player.update(0.55f, avatar);
                        logEvent(logFile, "AnimationStarted");
                    } else {
                        logEvent(logFile, "ImportedAssetStaticPreview");
                    }
                }
            } else if (frameCounter == 10) {
                logEvent(logFile, "AnimatedCaptureStarted");
                if (!captureBackbufferBmp(hwnd, captureDir + "\\v0_animated.bmp")) {
                    exitCode = 4;
                } else {
                    logEvent(logFile, "AnimatedCaptureCompleted");
                    logEvent(logFile, "VerifyCompleted");
                }
                gState.running = false;
            }
        } else if (frameCounter == 0) {
            frameCounter = 1;
        }

        SwapBuffers(hdc);
        Sleep(1);
    }

    gMpFb2Preview.shutdown();
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(hglrc);
    ReleaseDC(hwnd, hdc);
    DeleteObject(font);
    return exitCode;
}
