/*  Windows only, and part of the target LiveRoomNam (Neural Amp Modeler's Core, whose own sources stay unchanged):
    the target says from inside how it was built (docs/windows-port-plan.md 2.5.1, point 4).

    The whole program is built for a processor with AVX2 (CMakeLists.txt, LIVEROOM_ARCH), Core and Source/Amp.cpp
    among it: they are the files that see Eigen, and Eigen lays its types out by what the compiler is told (lined up
    to 16 bytes plain, to 32 with AVX2). Source/Amp.cpp has the same two lines. 32 on both sides is what "Eigen laid
    out one way" means; 16 (the switch lost here) stops the build, and so does 64 (AVX-512 given to one side). */

#ifndef __AVX2__
 #error "Neural Amp Modeler's Core (the target LiveRoomNam) is being built without /arch:AVX2: the whole program has it or the build stops (docs/windows-port-plan.md 2.5.1)."
#endif

#include <Eigen/Core>   // (found through the target's own include folders, as Core's sources find it)

static_assert (EIGEN_MAX_ALIGN_BYTES == 32, "Eigen in LiveRoomNam is not laid out for AVX2 (32 bytes): docs/windows-port-plan.md 2.5.1, point 4");
