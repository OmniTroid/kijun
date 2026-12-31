// expect: undefined: read through a glvalue of type char, which is not an unsigned ordinary character type, of a byte of the object representation of an object whose value is indeterminate ([basic.indet]/1) [basic.indet]/2
// [basic.indet]/1, /2 (S81): byte 0 of a B with dynamic storage duration holds a's bits (5) and indeterminate padding bits, so its
// value is indeterminate, and through char (signed) its read is undefined
struct B { unsigned a : 3; };
int main() { B* p = new B{5}; int r = *static_cast<char*>(static_cast<void*>(p)); delete p; return r; }
