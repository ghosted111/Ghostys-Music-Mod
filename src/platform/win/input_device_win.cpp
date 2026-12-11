#include "platform/input_device.hpp"
#include "platform/win/win_util.hpp"

namespace gmm::platform {

namespace {

// XINPUT_STATE layout (xinput.h), declared here to avoid a link-time XInput dependency.
struct XGamepad {
    WORD wButtons;
    BYTE bLeftTrigger;
    BYTE bRightTrigger;
    SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY;
};
struct XState {
    DWORD dwPacketNumber;
    XGamepad Gamepad;
};
using XInputGetStateFn = DWORD(WINAPI*)(DWORD, XState*);

class WinInput final : public InputDevice {
public:
    WinInput()
    {
        // In a VISE runner xinput1_4.dll is VISE's own proxy, already loaded; it forwards to the system's.
        for (const wchar_t* name : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) {
            HMODULE m = LoadLibraryW(name);
            if (m) {
                get_state_ = reinterpret_cast<XInputGetStateFn>(
                    reinterpret_cast<void*>(GetProcAddress(m, "XInputGetState")));
                if (get_state_) {
                    module_ = m;
                    break;
                }
                FreeLibrary(m);
            }
        }
    }
    ~WinInput() override
    {
        if (module_)
            FreeLibrary(module_);
    }

    bool key_down(int vk) override { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

    PadState pad() override
    {
        PadState ps;
        if (!get_state_)
            return ps;
        // Remember which slot answered; probing all four every frame is wasteful.
        for (int i = 0; i < 4; ++i) {
            const DWORD slot = static_cast<DWORD>((last_slot_ + i) % 4);
            XState st{};
            if (get_state_(slot, &st) == ERROR_SUCCESS) {
                last_slot_ = static_cast<int>(slot);
                ps.connected = true;
                ps.buttons = st.Gamepad.wButtons;
                ps.left_trigger = st.Gamepad.bLeftTrigger;
                ps.right_trigger = st.Gamepad.bRightTrigger;
                return ps;
            }
            if (i == 0 && ++miss_frames_ < 60)
                return ps;   // re-probe the other slots about once a second
        }
        miss_frames_ = 0;
        return ps;
    }

    bool game_focused() override
    {
        const HWND fg = GetForegroundWindow();
        if (!fg)
            return false;
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        return pid == GetCurrentProcessId();
    }

private:
    HMODULE module_ = nullptr;
    XInputGetStateFn get_state_ = nullptr;
    int last_slot_ = 0;
    int miss_frames_ = 0;
};

} // namespace

std::unique_ptr<InputDevice> create_input_device()
{
    return std::make_unique<WinInput>();
}

} // namespace gmm::platform
