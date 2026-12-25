// What is done around a call into an image: by a program of the system, its floating-point state and the mark of the
// thread (src/native); by an image, nothing (src/image).
#ifndef OKPLUG_ENTERED_H
#define OKPLUG_ENTERED_H
struct Entered {
    Entered();
    ~Entered();
    Entered(const Entered&) = delete;
    Entered& operator=(const Entered&) = delete;
    unsigned long long state = 0;
};
#endif
