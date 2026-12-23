// Copyright 2026 TriOrb, Inc.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <dlfcn.h>

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "rmw/rmw.h"

// The dynamic loader runs this when it finalizes this executable at process exit, after all
// exit handlers and before it finalizes the libraries that are still loaded.
// fake_rmw_implementation checks the variable when it is finalized.
__attribute__((destructor))
static void
mark_final_cleanup()
{
  setenv("UNLOAD_AT_EXIT_FINAL_CLEANUP", "1", 1);
}

static void
load_rmw_implementation_then_exit()
{
  unsetenv("UNLOAD_AT_EXIT_FINAL_CLEANUP");

  // rmw_implementation is loaded at runtime, as by an application that loads a module using
  // ROS 2, so the destructors of its static objects run as exit handlers.
  void * library = dlopen(RMW_IMPLEMENTATION_LIBRARY, RTLD_NOW | RTLD_LOCAL);
  if (nullptr == library) {
    std::fprintf(stderr, "dlopen() failed: %s\n", dlerror());
    std::exit(2);
  }
  auto get_implementation_identifier =
    reinterpret_cast<decltype(rmw_get_implementation_identifier) *>(
    dlsym(library, "rmw_get_implementation_identifier"));
  if (nullptr == get_implementation_identifier) {
    std::fprintf(stderr, "dlsym() failed: %s\n", dlerror());
    std::exit(3);
  }

  // Makes rmw_implementation load fake_rmw_implementation, selected by RMW_IMPLEMENTATION.
  const char * identifier = get_implementation_identifier();
  if (nullptr == identifier || 0 != std::strcmp(identifier, "fake_rmw_implementation")) {
    std::exit(1);
  }
  std::exit(0);
}

// Regression test for https://github.com/ros2/rmw_implementation/issues/301:
// when an exit handler of rmw_implementation, such as the destructor of a static object,
// unloads the RMW implementation library, the dynamic loader can also unmap rmw_implementation
// while that handler is still running.
TEST(UnloadAtExitDeathTest, not_unloaded_by_exit_handlers) {
  EXPECT_EXIT(load_rmw_implementation_then_exit(), ::testing::ExitedWithCode(0), "");
}
