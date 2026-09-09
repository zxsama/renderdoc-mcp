#include <renderdoc_replay.h>

// Test executables that load the replay library must opt out of capture hooks,
// just like the CLI and MCP entry points.
REPLAY_PROGRAM_MARKER()
