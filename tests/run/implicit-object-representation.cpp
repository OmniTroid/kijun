// expect: exit 0
// [basic.lval]/11, [intro.object]/13 (S68: a stop; S80): byte 0 of the object representation of an implicitly created int read
// through an unsigned char*, the int's value 1
int main() { int* q = static_cast<int*>(operator new(4)); *q = 1; unsigned char* c = static_cast<unsigned char*>(static_cast<void*>(q)); int r = *c; operator delete(q); return r == 1 || r == 0 ? 0 : 1; }
