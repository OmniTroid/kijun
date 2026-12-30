// expect: not in the reference yet
// [intro.object]/13, /16, [basic.indet]/1 (S70): a float read through the result of the call on an int's storage needs a float created
// there, whose value would come from the int's object representation (the bytes keep their values), which the machine does not model
#include <new>
int main() { int x = 1; float* f = static_cast<float*>(operator new(sizeof(float), &x)); return *f == 0.0f ? 0 : 1; }
