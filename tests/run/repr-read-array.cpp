// expect: exit 2
// [basic.lval]/11, [conv.lval]/3.4 (S80; MODEL.md 9.1's S80 [I]): an array object read through unsigned char: byte 0 of its object
// representation, its first element's
int main() { int a[2] = {258, 3}; return *static_cast<unsigned char*>(static_cast<void*>(&a)); }
