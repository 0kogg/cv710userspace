#include "WindowsErrorSink.h"

#include <cstdlib>
#include <exception>
#include <windows.h>
#include <winuser.h>

namespace error {
    void WindowsErrorSink::catchErrors(const std::function<void()> &run) {
        try {
            run();
        } catch (const std::exception &e) {
            MessageBoxA(nullptr, e.what(), "cv710userspace error", MB_ICONERROR);
            std::exit(-1);
        } catch (...) {
            MessageBoxA(nullptr, "Unknown error occurred.", "cv710userspace error", MB_ICONERROR);
            std::exit(-1);
        }
    }
}