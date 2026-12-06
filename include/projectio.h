#pragma once
// .d2a project save/load. Format is documented byte-for-byte in
// documentation/FORMAT_D2A.md and a host-side generator/verifier lives
// in tests/generate_example_d2a.py.
#include "model.h"
#include <string>

namespace d2a {
bool saveProjectFile(const Project& p, const char* path, std::string& err);
bool loadProjectFile(Project& out, const char* path, std::string& err, bool& checksumWarned);
} // namespace d2a
