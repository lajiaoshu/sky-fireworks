#pragma once

/* Called from WinterFireworks.ino so the sketch also builds as a plain
   Arduino sketch: Arduino only auto-compiles src/*.cpp, not setup()/loop(). */
void wf_setup(void);
void wf_loop(void);
