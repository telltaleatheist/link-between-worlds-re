// An object of the tests' own made anew in its place, for the classes that can't be assigned.
#ifndef ALBW_TESTS_OBJECTS_RENEW_H
#define ALBW_TESTS_OBJECTS_RENEW_H

#include <new>

namespace objtest {

template <class T>
void renew(T& object) {
    object.~T();
    new (&object) T();
}

}  // namespace objtest

#endif
