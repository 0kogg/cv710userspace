#include "SimpleErrorSink.h"

#include <cstdlib>
#include <exception>
#include <iostream>

namespace error {
    void SimpleErrorSink::catchErrors(const std::function<void()> &run) {
        try {
            run();
        } catch (const std::exception &e) {
            std::cerr << "Error occurred: " << e.what() << std::endl;
            std::exit(-1);
        } catch (...) {
            std::cerr << "Error occurred: unknown exception" << std::endl;
            std::exit(-1);
        }
    }
}