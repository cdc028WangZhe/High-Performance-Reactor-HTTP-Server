#pragma once

#include <string>

namespace reactornet
{

bool daemonize(const std::string& workDir = "/",
               const std::string& redirectPath = "/dev/null");

}