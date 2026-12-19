#pragma once
#include <string>

class Server {
public:
    static void run(int port = 8080, bool openBrowser = true);
};
