// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created in storage whose bytes had values, with no value written since, whose value would come from that storage's object representation ([intro.object]/13, [basic.types.general]/4; build order step 4) or be indeterminate, is not in the reference yet
// [intro.object]/13, /16, [basic.indet]/1 (S70; S76: the float is created, the stop is at its read): a float read through the result
// of the call on an int's storage needs a float created there, whose value would come from the int's object representation
#include <new>
int main() { int x = 1; float* f = static_cast<float*>(operator new(sizeof(float), &x)); return *f == 0.0f ? 0 : 1; }
