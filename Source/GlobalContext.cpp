#include "GlobalContext.h"

#include "ExternalGUI/ExternalWindow.h"

#if IS_WIN32()
#include <imgui/imgui_impl_dx9.h>
#include <imgui/imgui_impl_win32.h>
#else
#include <imgui/imgui_impl_sdl.h>
#include <imgui/imgui_impl_opengl3.h>

#include "SdlFunctions.h"
#endif

#include "EventListener.h"
#include "GameData.h"
#include "GUI.h"
#include "Hooks.h"
#include "InventoryChanger/InventoryChanger.h"
#include "Memory.h"
#include "Hacks/Aimbot.h"
#include "Hacks/Backtrack.h"
#include "Hacks/Chams.h"
#include "Hacks/EnginePrediction.h"
#include "Hacks/Glow.h"
#include "Hacks/Misc.h"
#include "Hacks/Sound.h"
#include "Hacks/StreamProofESP.h"
#include "Hacks/Triggerbot.h"
#include "Hacks/Visuals.h"
#include "CSGO/ClientClass.h"
#include "CSGO/Constants/ClassId.h"
#include "CSGO/Constants/FrameStage.h"
#include "CSGO/Constants/GameEventNames.h"
#include "CSGO/Constants/UserMessages.h"
#include "CSGO/Engine.h"
#include "CSGO/Entity.h"
#include "CSGO/EntityList.h"
#include "CSGO/GlobalVars.h"
#include "CSGO/InputSystem.h"
#include "CSGO/LocalPlayer.h"
#include "CSGO/ModelRender.h"
#include "CSGO/Recv.h"
#include "CSGO/SoundEmitter.h"
#include "CSGO/SoundInfo.h"
#include "CSGO/StudioRender.h"
#include "CSGO/Surface.h"
#include "CSGO/UserCmd.h"
#include "CSGO/ViewSetup.h"
#include "CSGO/PODs/RenderableInfo.h"

#include "Interfaces/ClientInterfaces.h"

// Global pointer to access GlobalContext from external GUI
GlobalContext* g_GlobalContext = nullptr;

#include "Platform/DynamicLibrary.h"

#if IS_LINUX()

int pollEvent(SDL_Event* event) noexcept;

#endif

#if IS_WIN32() || IS_WIN64()
GlobalContext::GlobalContext(HMODULE moduleHandle)
    : moduleHandle{ moduleHandle }
#elif IS_LINUX()
GlobalContext::GlobalContext()
#endif
{
    const DynamicLibrary clientDLL{ csgo::CLIENT_DLL };
    const DynamicLibrary engineDLL{ csgo::ENGINE_DLL };

    PatternNotFoundHandler patternNotFoundHandler;
    retSpoofGadgets.emplace(PatternFinder{ clientDLL.getCodeSection().raw(), patternNotFoundHandler }, PatternFinder{ engineDLL.getCodeSection().raw(), patternNotFoundHandler });
}

#if IS_LINUX()
int GlobalContext::pollEventHook(SDL_Event* event)
{
    const auto result = pollEvent(event);

    if (state == GlobalContextState::Initialized) {
        // Internal GUI полностью отключен - используем только внешнее окно
    } else if (state == GlobalContextState::NotInitialized) {
        state = GlobalContextState::Initializing;
        // НЕ создаём ImGui контекст - это делает внешнее окно!
        // ImGui::CreateContext();
        initialize();
        state = GlobalContextState::Initialized;
    }
    
    return result;
}

void GlobalContext::swapWindowHook(SDL_Window* window)
{
    // ОТКЛЮЧЕНО - не инициализируем ImGui внутри игры
    // [[maybe_unused]] static const auto _ = ImGui_ImplSDL2_InitForOpenGL(window, nullptr);

    // НЕ обновляем фичи - они работают через хуки игры
    
    // Только очистка неиспользуемых ресурсов
    GameData::clearUnusedAvatars();
    if (features.has_value())
        features->inventoryChanger.clearUnusedItemIconTextures();

    hooks->swapWindow(window);
}

#endif

void GlobalContext::renderFrame()
{
    // ПОЛНОСТЬЮ ОТКЛЮЧЕНО - НЕ ОБНОВЛЯЕМ фичи вообще
    // Фичи будут работать только через хуки игры (createMove, frameStageNotify и т.д.)
    // updateInput() больше не нужен - это только для GUI hotkeys которого нет
}

void GlobalContext::enable()
{
#if IS_WIN32() || IS_WIN64()
    windowProcedureHook.emplace(FindWindowW(L"Valve001", nullptr));
#elif IS_LINUX()
    SdlFunctions sdlFunctions{ DynamicLibrary{ "libSDL2-2.0.so.0" } };
    pollEvent = *reinterpret_cast<decltype(pollEvent)*>(sdlFunctions.pollEvent);
    *reinterpret_cast<decltype(::pollEvent)**>(sdlFunctions.pollEvent) = ::pollEvent;
#endif
}

void GlobalContext::initialize()
{
    const DynamicLibrary clientDll{ csgo::CLIENT_DLL };
    clientInterfaces = createClientInterfacesPODs(InterfaceFinderWithLog{ InterfaceFinder{ clientDll, retSpoofGadgets->client } });
    const DynamicLibrary engineDll{ csgo::ENGINE_DLL };
    engineInterfacesPODs = createEngineInterfacesPODs(InterfaceFinderWithLog{ InterfaceFinder{ engineDll, retSpoofGadgets->client } });

    interfaces.emplace();
    PatternNotFoundHandler patternNotFoundHandler;
    const PatternFinder clientPatternFinder{ clientDll.getCodeSection().raw(), patternNotFoundHandler };
    const PatternFinder enginePatternFinder{ engineDll.getCodeSection().raw(), patternNotFoundHandler };

    memory.emplace(ClientPatternFinder{ clientPatternFinder }, EnginePatternFinder{ enginePatternFinder }, std::get<csgo::ClientPOD*>(*clientInterfaces), *retSpoofGadgets);

    hooks.emplace(
#if IS_LINUX()
        pollEvent,
#endif
        *memory, std::get<csgo::ClientPOD*>(*clientInterfaces), getEngineInterfaces(), getOtherInterfaces(), clientDll, engineDll, DynamicLibrary{ csgo::VSTDLIB_DLL }, DynamicLibrary{ csgo::VGUIMATSURFACE_DLL });

    Netvars::init(ClientInterfaces{ retSpoofGadgets->client, *clientInterfaces }.getClient());
    gameEventListener.emplace(getEngineInterfaces().getGameEventManager(memory->getEventDescriptor));

    randomGenerator.emplace();
    features.emplace(createFeatures(*memory, ClientInterfaces{ retSpoofGadgets->client, *clientInterfaces }, getEngineInterfaces(), getOtherInterfaces(), ClientPatternFinder{ clientPatternFinder }, EnginePatternFinder{ enginePatternFinder }, *randomGenerator));
    config.emplace(*features, getOtherInterfaces(), *memory);
    features->chams.setModelRenderHooks(&hooks->modelRenderHooks);

    // Создаём gui объект БЕЗ инициализации ImGui (только для проверок gui->isOpen())
    gui.emplace();
    
    // Включаем хуки обратно
    hooks->install();
    
    // Set global pointer for external GUI
    g_GlobalContext = this;
    
    // Запуск внешнего окна GUI
    g_ExternalWindow = new ExternalWindow();
    g_ExternalWindow->start();
}
