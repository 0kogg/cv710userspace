#include "WindowsErrorSink.h"

#include <exception>
#include <iostream>
#include <windows.h>
#include <winuser.h>

namespace error {
    bool WindowsErrorSink::catchErrors(const std::function<void()> &run) {
        try {
            run();
            return true;
        } catch (const std::exception &e) {
            std::cerr << "Error occurred: " << e.what() << std::endl;
            MessageBoxA(nullptr, e.what(), "cv710userspace error", MB_ICONERROR);
        } catch (...) {
            std::cerr << "Error occurred: unknown exception" << std::endl;
            MessageBoxA(nullptr, "Unknown error occurred.", "cv710userspace error", MB_ICONERROR);
        }
        return false;
    }
}