#include "SimpleErrorSink.h"

#include <exception>
#include <iostream>

namespace error {
    bool SimpleErrorSink::catchErrors(const std::function<void()> &run) {
        try {
            run();
            return true;
        } catch (const std::exception &e) {
            std::cerr << "Error occurred: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "Error occurred: unknown exception" << std::endl;
        }
        return false;
    }
}