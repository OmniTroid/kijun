// expect: not in the reference yet
// [basic.lval]/11, [basic.types.general]/4 (S68): the object representation of an implicitly created int read through an
// unsigned char*: an access the machine does not model (byte-level storage)
int main() { int* q = static_cast<int*>(operator new(4)); *q = 1; unsigned char* c = static_cast<unsigned char*>(static_cast<void*>(q)); int r = *c; operator delete(q); return r == 1 || r == 0 ? 0 : 1; }
