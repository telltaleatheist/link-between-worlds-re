// What the framework's run (0x004A12E0) allocates and writes, as native objects written out in the 3DS layout for
// tests/objects/block_image.h: the method tree manager, the task manager, the Prepare Thread with its delegate, queue
// and OS object, the first task and the request pool, and the few words the run writes into blocks that were there
// already (the framework's three, the thread manager's list). tests/objects/startup_run.py reads the original's side.
#ifndef ALBW_TESTS_OBJECTS_TASKS_IMAGE_H
#define ALBW_TESTS_OBJECTS_TASKS_IMAGE_H

#include <cstdint>
#include <map>
#include <string>

#include "block_image.h"
#include "game/sead/framework.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/task.h"
#include "game/sead/task_scene.h"

namespace albw {
class GameThread;
}

namespace objtest {

// The 3DS address of each text the original's code holds that the objects point at (read from the original by the
// test and given to us), by its characters. A text not given stops the program.
void setLiterals(const std::map<std::string, uint32_t>& literals);

// Where the original's side puts each thread's thread-local block, which a held lock names as its owner: the main
// thread's at `base`, the thread with handle handleBase + n at base + step * n.
// The 3DS address a factory of the test's stands at (the original's side keeps its own code there).
void setTestFactory(void* (*f)(void*), uint32_t address3ds);
void setThreadLocal(uint32_t base, uint32_t step, uint32_t handleBase);
// The list a test puts a task in: a head of the test's own, at a 3DS address of its own.
void setTestList(const sead::ListImpl* list, uint32_t address3ds);

// The tasks the root task's factories make (src/game/sead/task_scene.h), and the words their destruction changes.
void writeTask(BlockImage& image, const sead::AudioTask& task);
void writeTask(BlockImage& image, const sead::TaskRender& task);
// A scene task as far as its base's part (0xBC bytes); the writer, for the rest.
BlockImage::Writer writeSceneTask(BlockImage& image, const sead::Task48D088& task, uint32_t vtable, uint32_t nameAddr);
void writeTask(BlockImage& image, const sead::TaskRoot& task);
// The input task's block as far as its calc task's part and instance byte (+0xBC); the writer, for the rest.
BlockImage::Writer writeTask(BlockImage& image, const sead::ControllerMgr& task);
void writeTaskLinks(BlockImage& image, const sead::TaskBase& task, const sead::MethodTreeNode* const* nodes,
                    int nodeCount);

// Everything the run made, from the framework it ran on.
void writeRun(BlockImage& image, const sead::Framework105C64& framework);

// A game thread (src/game/app/game_threads.h) as the engine's prepare leaves it (0x0014A728), with its queue and OS
// object; its stack is left out (the original's thread runs on it). Its place in the thread manager's list as the
// node's words; the list's head and the node before it are writeThreadList's.
void writeGameThread(BlockImage& image, const albw::GameThread& thread);
// A thread's sead::Thread part (+0x00 to +0x8B) with its vtables (+0x00, +0x18), its queue and its OS object.
void writeThreadBase(BlockImage& image, const sead::Thread& thread, uint32_t vtable, uint32_t vtable18);
// A game thread destroyed through its vtable's slot +0x00, as a heap's destruction destroys its disposers, and written
// as the destructors leave it (its queue buffer, stack and OS thread object given back, so not written).
// Returns the 3DS address its blocking queue keeps (+0x20), for the writer.
uint32_t destroyGameThread(albw::GameThread* thread);
void writeDestroyedGameThread(BlockImage& image, const albw::GameThread& thread, uint32_t queueBuffer);
// The array of busy threads and its flag at 0x00712588 (+0x14 to +0x37).
void writeBusyThreads(BlockImage& image);

// The thread manager's list after threads joined it: the head's words and count, and the next word of `oldLast`, the
// node that was last before (its head's next word when the list was empty).
void writeThreadList(BlockImage& image, const sead::ListNode* oldLast);

// A task made after the run (the start-up test's 'task'), as writeRun writes the first.
void writeTask(BlockImage& image, const sead::NullFaderTask& task);
// A sead::Task's 0x1EC bytes with the vtable of the class it is, its name's text at `nameAddr`: the writer of its block,
// for the class's own fields after.
BlockImage::Writer writeSeadTask(BlockImage& image, const sead::Task& task, uint32_t vtable, uint32_t nameAddr);

}  // namespace objtest

#endif
