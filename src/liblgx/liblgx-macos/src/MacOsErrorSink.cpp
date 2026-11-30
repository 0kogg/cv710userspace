#include "MacOsErrorSink.h"

#include <exception>
#include <iostream>

namespace error {
    bool MacOsErrorSink::catchErrors(const std::function<void()> &run) {
        try {
            run();
            return true;
        } catch (const std::exception &e) {
            std::cerr << "Error: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "Error: unknown exception" << std::endl;
        }
        return false;
    }
}