"""The environment that has our program's new memory filled with a pattern, so a byte nobody set can't pass by luck
(docs/testing.md, "New memory filled with a pattern"). New memory is 0xAA and freed memory 0x55: on macOS by
MallocScribble, on Linux by glibc's MALLOC_PERTURB_, which fills new memory with the value's complement."""
FILLED = {'MallocScribble': '1', 'MALLOC_PERTURB_': '85'}
