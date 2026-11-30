#include "MacOsErrorSink.h"

#include <cstdlib>
#include <exception>
#include <iostream>

namespace error {
    void MacOsErrorSink::catchErrors(const std::function<void()> &run) {
        try {
            run();
        } catch (const std::exception &e) {
            std::cerr << "Error: " << e.what() << std::endl;
            std::exit(-1);
        } catch (...) {
            std::cerr << "Error: unknown exception" << std::endl;
            std::exit(-1);
        }
    }
}