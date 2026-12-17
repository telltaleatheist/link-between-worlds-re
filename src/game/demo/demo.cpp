#include "game/demo/demo.h"

namespace albw {

Demo* Demo::sInstance;

// 0x0055EC28
void DemoCommandType34::run(Demo& demo) {
    demo.m23F8 = 2;
}

// 0x0054F504
void DemoCommandType35::run(Demo& demo) {
    demo.m2402 = 1;
}

// 0x004B086C: empties the queue from its back, running only the commands of types 0x2D and 0x35 on the way. The
// commands stay in the demo's heap, which is freed as a whole.
void Demo::discardQueuedCommands() {
    Demo* demo = sInstance;
    if (!demo)
        return;
    demo->m2403 = 1;
    while (demo->commands.size() > 0) {
        DemoCommand* command = demo->commands.popBack();
        if (command && (command->type == 0x2D || command->type == 0x35))
            command->run(*demo);
    }
}

// 0x004B4914: a command of type 0x34 at the front of the queue, built on the demo's heap when it has one. A full heap
// queues a null command.
void Demo::queueCommandType34(const DemoTimeSource& source) {
    sead::ScopedCurrentHeapSetter heap(commandHeap);
    commands.insert(0, game_new<DemoCommandType34>(source.m19C34));
}

}  // namespace albw
