// sead's delegates: an object and one of its member functions, called through a base class that knows neither.
#ifndef ALBW_GAME_SEAD_DELEGATE_H
#define ALBW_GAME_SEAD_DELEGATE_H

#include <cstdint>

namespace sead {

class IDelegate {
public:
    virtual void invoke() = 0;   // slot 0 (+0x00)

protected:
    ~IDelegate() = default;
};

// sead::Delegate<T> (0x10 bytes on the 3DS: the vtable, the object at +0x04, the member function at +0x08 as an
// 8-byte pointer to member). Each owner class has its own vtable (0x006F7ADC, 0x006F7710, 0x006F7B3C, ...).
template <class T>
class Delegate : public IDelegate {
public:
    static constexpr uint32_t k3dsSize = 0x10;
    using Method = void (T::*)();

    Delegate() = default;   // 0x0010D0C0, 0x0010BE44, 0x0010BE70: no object, no method (the null entry of a table)
    Delegate(T* object_, Method method_) : object(object_), method(method_) {}

    // 0x0068B45C (and its twins in the other vtables): nothing without an object or a method.
    void invoke() override {
        if (object && method)
            (object->*method)();
    }

    T* object = nullptr;        // +0x04
    Method method = nullptr;    // +0x08
};

// sead's one-argument delegates (the same 0x10 bytes): the call passes its argument on to the member function. The
// invoke code is the same instructions as Delegate's (0x0068BB24, 0x0068BAD4, ...): a float argument rides in s0.
template <class A1>
class IDelegate1 {
public:
    virtual void invoke(A1 a1) = 0;   // slot 0 (+0x00)

protected:
    ~IDelegate1() = default;
};

template <class T, class A1>
class Delegate1 : public IDelegate1<A1> {
public:
    static constexpr uint32_t k3dsSize = 0x10;
    using Method = void (T::*)(A1);

    Delegate1() = default;
    Delegate1(T* object_, Method method_) : object(object_), method(method_) {}

    void invoke(A1 a1) override {
        if (object && method)
            (object->*method)(a1);
    }

    T* object = nullptr;        // +0x04
    Method method = nullptr;    // +0x08
};

// The same with an answer (0x00685E30, 0x006854D8, 0x00686A0C, 0x00684450): 0 without an object or a method.
template <class R, class A1>
class IDelegateR1 {
public:
    virtual R invoke(A1 a1) = 0;   // slot 0 (+0x00)

protected:
    ~IDelegateR1() = default;
};

template <class T, class R, class A1>
class DelegateR1 : public IDelegateR1<R, A1> {
public:
    static constexpr uint32_t k3dsSize = 0x10;
    using Method = R (T::*)(A1);

    DelegateR1() = default;
    DelegateR1(T* object_, Method method_) : object(object_), method(method_) {}

    R invoke(A1 a1) override { return object && method ? (object->*method)(a1) : R{}; }

    T* object = nullptr;        // +0x04
    Method method = nullptr;    // +0x08
};

// With two arguments (0x00687308, 0x00687478).
template <class R, class A1, class A2>
class IDelegateR2 {
public:
    virtual R invoke(A1 a1, A2 a2) = 0;   // slot 0 (+0x00)

protected:
    ~IDelegateR2() = default;
};

template <class T, class R, class A1, class A2>
class DelegateR2 : public IDelegateR2<R, A1, A2> {
public:
    using Method = R (T::*)(A1, A2);

    DelegateR2(T* object_, Method method_) : object(object_), method(method_) {}

    R invoke(A1 a1, A2 a2) override { return object && method ? (object->*method)(a1, a2) : R(); }

    T* object;        // +0x04
    Method method;    // +0x08
};

// sead's two-argument delegates (the same 0x10 bytes): the call passes both arguments on to the member function.
template <class A1, class A2>
class IDelegate2 {
public:
    virtual void invoke(A1 a1, A2 a2) = 0;   // slot 0 (+0x00)

protected:
    ~IDelegate2() = default;
};

// sead::Delegate2<T, A1, A2> (vtable 0x006F7D28 for the task manager's): invoke 0x0068C464, nothing without an object
// or a method.
template <class T, class A1, class A2>
class Delegate2 : public IDelegate2<A1, A2> {
public:
    static constexpr uint32_t k3dsSize = 0x10;
    using Method = void (T::*)(A1, A2);

    Delegate2(T* object_, Method method_) : object(object_), method(method_) {}

    void invoke(A1 a1, A2 a2) override {
        if (object && method)
            (object->*method)(a1, a2);
    }

    T* object = nullptr;        // +0x04
    Method method = nullptr;    // +0x08
};

}  // namespace sead

#endif
