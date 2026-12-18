#include "riffcore/Version.h"

#include <cstring>
#include <iostream>

int main (int argc, char** argv)
{
    if (argc == 2 && std::strcmp (argv[1], "--version") == 0)
    {
        std::cout << riff::versionString() << "\n";
        return 0;
    }

    std::cerr << "Usage: riffcli --version\n";
    return 2;
}