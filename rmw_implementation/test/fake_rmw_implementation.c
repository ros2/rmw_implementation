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

// An RMW implementation for test_unload_at_exit.
// It only provides its identifier, and it ends the process with an error if it is unloaded
// by an exit handler.
// It is written in C so that the dynamic loader can always unload it.

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "rmw/rmw.h"

const char *
rmw_get_implementation_identifier(void)
{
  return "fake_rmw_implementation";
}

__attribute__((destructor))
static void
check_not_unloaded_by_exit_handler(void)
{
  // test_unload_at_exit sets this variable when the dynamic loader finalizes the test executable,
  // which happens after all exit handlers.
  if (NULL == getenv("UNLOAD_AT_EXIT_FINAL_CLEANUP")) {
    fputs("fake_rmw_implementation was unloaded by an exit handler\n", stderr);
    _exit(42);
  }
}
