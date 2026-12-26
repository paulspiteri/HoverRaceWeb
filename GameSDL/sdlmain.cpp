#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "SDLGameApp.h"
#include <bitset>
#include <future>
#include <optional>
#include <filesystem>

#include "backends/imgui_impl_sdl3.h"
#include "WebPeerInterface.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

SDL_Window *glWindow = nullptr;
SDL_GLContext glContext = nullptr;
MR_SDLGameApp *game = nullptr;
int lControlState = 0;
int gPlayerId = 0;
std::string gTrackName = "Steeplechase.trk";
bool gHasWeapons = true;
int gLaps = 5;
int gWindowWidth = 640;
int gWindowHeight = 400;

std::array<PeerStatus, WebPeerInterface::eMaxClient> gPeerStatus; // load here default values before game starts
std::vector<unsigned char> gPendingGhostData; // ghost data to load when game starts

extern "C" {
    void Quit()
    {
        SDL_Event quit_event;
        quit_event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit_event);
    }

    void ChangeWindowSize(const int width, const int height) {
        std::cout << "ChangeWindowSize " << width << "x" << height << std::endl;
        if (glWindow == nullptr)
        {
            std::cout << "ChangeWindowSize: no window - storing value" << std::endl;
            gWindowWidth = width;
            gWindowHeight = height;
        } else
        {
            SDL_SetWindowSize(glWindow, width, height);
        }
    }

    void ConfigureGame(int playerId, const char* trackName, bool hasWeapons, int laps) {
        printf("ConfigureGame: Player %d, Track: %s, Weapons: %s, Laps: %d\n",
               playerId, trackName, hasWeapons ? "enabled" : "disabled", laps);
        gPlayerId = playerId;
        gTrackName = std::string(trackName);
        gHasWeapons = hasWeapons;
        gLaps = laps;
    }

    void SetPeerStatus(int playerId, bool isConnected, int minLatency, int avgLatency) {
        if (game == nullptr)
        {
            gPeerStatus.at(playerId).isConnected = isConnected;
            gPeerStatus.at(playerId).minLatency = minLatency;
            gPeerStatus.at(playerId).avgLatency = avgLatency;
            if (isConnected)
            {
                printf("SetPeerStatus: Player %d - MinLatency: %d, AvgLatency: %d\n", playerId, minLatency, avgLatency);
            }
        }
        else
        {
            if (!isConnected)
            {
                game->DisconnectPlayer(playerId);
            }
        }
    }

    void SetCurrentWeapon(int weaponType) {
        if (game != nullptr) {
            // Convert int to weapon enum: 0=Missile, 1=Mine, 2=PowerUp
            auto weapon = static_cast<MR_MainCharacter::eWeapon>(weaponType);
            game->SetCurrentWeapon(weapon);
        }
    }

    void LoadBestLapGhost(const unsigned char* ghostData, int dataSize) {
        if (ghostData == nullptr || dataSize <= 0) {
            return;
        }

        // If game is already running, load it immediately
        if (game != nullptr) {
            game->LoadBestLapGhost(ghostData, dataSize);
        }
        else
        {
            // Store ghost data for later if game hasn't started yet
            gPendingGhostData.clear();
            gPendingGhostData.assign(ghostData, ghostData + dataSize);
            std::cout << "Stored pending ghost data (" << dataSize << " bytes)" << std::endl;
        }
    }
}

std::optional<std::string> GetTrack() {
    if (std::filesystem::exists(gTrackName)) {
        std::cout << "Selected track: " << gTrackName << std::endl;
        return gTrackName;
    } else {
        std::cout << "Attempting to select a track... " << std::endl;
        std::promise<std::optional<std::string> > dialogPromise;
        std::future<std::optional<std::string> > dialogFuture = dialogPromise.get_future();

        SDL_ShowOpenFileDialog([](void *userdata, const char *const*filelist, int filter) {
            auto dialogPromise = static_cast<std::promise<std::optional<std::string> > *>(userdata);
            if (filelist && *filelist && filelist[0][0] != '\0') {
                std::cout << "Track selected " << filelist[0] << std::endl;
                dialogPromise->set_value(filelist[0]);
            } else {
                std::cout << "Did not select a track file." << std::endl;
                dialogPromise->set_value(std::nullopt);
            }
        }, &dialogPromise, NULL, NULL, 0, NULL, FALSE);

        // Pump events while waiting — the portal callback is delivered via the event loop
        while (dialogFuture.wait_for(std::chrono::milliseconds(10)) != std::future_status::ready) {
            SDL_PumpEvents();
        }
        return dialogFuture.get();
    }
}

SDL_AppResult SDL_AppInit(void **appstate, int argc, char *argv[]) {
    MR_SoundServer::Init();

    #ifdef __EMSCRIPTEN__
    auto windowTitle = "HoverRace Web";
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
    #else
    auto windowTitle = "GLHoverRace";
    #endif

    glWindow = SDL_CreateWindow(windowTitle,
                                gWindowWidth, gWindowHeight,
                                SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!glWindow) {
        SDL_Log("Couldn't create gl window =: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    SDL_SetWindowMinimumSize(glWindow, gWindowWidth, gWindowHeight);
    std::cout << "Created Windows and Renderer" << std::endl;

#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#endif
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 16);
    glContext = SDL_GL_CreateContext(glWindow);
    if (!glContext) {
        SDL_Log("Failed to create GL context with 16x MSAA: %s. Trying 4x.", SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
        glContext = SDL_GL_CreateContext(glWindow);
    }
    if (!glContext) {
        SDL_Log("Failed to create GL context with 4x MSAA: %s. Trying without MSAA.", SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
        glContext = SDL_GL_CreateContext(glWindow);
    }
    if (!glContext) {
        SDL_Log("Failed to create GL context: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    SDL_GL_SetSwapInterval(1); // VSync
    SDL_GL_MakeCurrent(glWindow, glContext);

    game = new MR_SDLGameApp(glWindow, glContext);
    game->InitGame();
    std::cout << "Init Game completed" << std::endl;

    auto track = GetTrack();
    if (!track.has_value())
    {
        return SDL_APP_FAILURE;
    }
    ASSERT(gPlayerId >= 0);
    game->LoadSelectedTrack(track.value().c_str(), gPlayerId, gPeerStatus, gHasWeapons, gLaps);

    // Load pending ghost data if any was set before game started
    if (!gPendingGhostData.empty()) {
        std::cout << "Loading pending ghost data (" << gPendingGhostData.size() << " bytes)" << std::endl;
        game->LoadBestLapGhost(gPendingGhostData.data(), static_cast<int>(gPendingGhostData.size()));
        gPendingGhostData.clear();
    }

    ImGui_ImplSDL3_InitForOther(glWindow);
    return SDL_APP_CONTINUE;

}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event) {
    ImGui_ImplSDL3_ProcessEvent(event);

    if (
        event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    }

    if (event->window.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        return SDL_APP_SUCCESS;
    }

    if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP) {
        if (event->key.repeat) {
            return SDL_APP_CONTINUE;
        }

        if (event->type == SDL_EVENT_KEY_DOWN) {
            switch (event->key.key) {
                case SDLK_H:
                    if (game && !(event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
                        game->ToggleTextures();
                    break;
                case SDLK_LSHIFT:
                case SDLK_RSHIFT:
                    lControlState |= MR_MainCharacter::eMotorOn;
                    break;
                case SDLK_RIGHT:
                    lControlState |= MR_MainCharacter::eRight;
                    break;
                case SDLK_LEFT:
                    lControlState |= MR_MainCharacter::eLeft;
                    break;
                case SDLK_DOWN:
                    lControlState |= MR_MainCharacter::eBreakDirection;
                    break;
                case SDLK_UP:
                    lControlState |= MR_MainCharacter::eJump;
                    break;
                case SDLK_LCTRL:
                case SDLK_RCTRL:
                    lControlState |= MR_MainCharacter::eFire;
                    break;
                case SDLK_TAB:
                    lControlState |= MR_MainCharacter::eSelectWeapon;
                    break;
            }
        } else if (event->type == SDL_EVENT_KEY_UP) {
            switch (event->key.key) {
                case SDLK_LSHIFT:
                case SDLK_RSHIFT:
                    lControlState &= ~MR_MainCharacter::eMotorOn;
                    break;
                case SDLK_RIGHT:
                    lControlState &= ~MR_MainCharacter::eRight;
                    break;
                case SDLK_LEFT:
                    lControlState &= ~MR_MainCharacter::eLeft;
                    break;
                case SDLK_DOWN:
                    lControlState &= ~MR_MainCharacter::eBreakDirection;
                    break;
                case SDLK_UP:
                    lControlState &= ~MR_MainCharacter::eJump;
                    break;
                case SDLK_LCTRL:
                case SDLK_RCTRL:
                    lControlState &= ~MR_MainCharacter::eFire;
                    break;
                case SDLK_TAB:
                    lControlState &= ~MR_MainCharacter::eSelectWeapon;
                    break;
            }
        }
    } else if (event->type == SDL_EVENT_WINDOW_RESIZED) {
        if (event->window.windowID == SDL_GetWindowID(glWindow)) {
            std::cout << "GL Window resized " << event->window.data1 << " x " << event->window.data2 << std::endl;
            game->SetOpenGLResolution(event->window.data1, event->window.data2);
        }
    }

    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate) {
    // necessary to re-set the control state on each frame because the existing code polled in the game loop
    game->SetControlState(lControlState);
    if (game->Simulate())
    {
        game->RefreshView();
    }

    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult result) {
    std::cout << "AppQuit" << std::endl;
    // SDL also calls AppQuit when startup fails before the ImGui SDL backend is ready.
    if (ImGui::GetCurrentContext() && ImGui::GetIO().BackendPlatformUserData) {
        ImGui_ImplSDL3_Shutdown();
    }

    delete game;
    game = nullptr;

    SDL_GL_DestroyContext(glContext);
    SDL_DestroyWindow(glWindow);

#ifdef __EMSCRIPTEN__
    std::cout << "Exiting emscripten" << std::endl;
    emscripten_force_exit(0);
#endif
}
