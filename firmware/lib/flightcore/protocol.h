// Yer istasyonu -> drone metin protokolü (bkz. docs/protocol.md)
#pragma once
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace fc {

enum class CmdType { Invalid, Arm, Disarm, Kill, Control, Gains };

struct Command {
  CmdType type = CmdType::Invalid;
  float v[4] = {0, 0, 0, 0};  // Control: gaz, roll, pitch, yaw | Gains: kp, ki, kd
  int loop = 0;               // Gains: 0 rate roll/pitch, 1 rate yaw
};

inline bool inRange(float x, float lo, float hi) { return isfinite(x) && x >= lo && x <= hi; }

inline Command parseCommand(const char *s) {
  Command c;
  char extra;
  if (!strcmp(s, "ARM")) c.type = CmdType::Arm;
  else if (!strcmp(s, "DISARM")) c.type = CmdType::Disarm;
  else if (!strcmp(s, "KILL")) c.type = CmdType::Kill;
  else if (sscanf(s, "C %f %f %f %f %c", &c.v[0], &c.v[1], &c.v[2], &c.v[3], &extra) == 4) {
    if (inRange(c.v[0], 0, 1) && inRange(c.v[1], -1, 1) && inRange(c.v[2], -1, 1) && inRange(c.v[3], -1, 1))
      c.type = CmdType::Control;
  } else if (sscanf(s, "G %d %f %f %f %c", &c.loop, &c.v[0], &c.v[1], &c.v[2], &extra) == 4) {
    if ((c.loop == 0 || c.loop == 1) && inRange(c.v[0], 0, 0.02f) && inRange(c.v[1], 0, 0.02f) &&
        inRange(c.v[2], 0, 0.001f))
      c.type = CmdType::Gains;
  }
  return c;
}

}  // namespace fc
