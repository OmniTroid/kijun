// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (the object representation of a pointer, a pointer to member, a std::nullptr_t or a record of the dynamic type, which needs provenance) is not in the reference yet
// [basic.lval]/11 (S80; DESIGN.md component 1): the bytes of a pointer are not modelled (provenance, build order step 4)
int main() { int y = 0; int* q = &y; unsigned char c = *static_cast<unsigned char*>(static_cast<void*>(&q)); (void)c; return 0; }
