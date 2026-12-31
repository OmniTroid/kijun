// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (a byte of a bit-field) is not in the reference yet
// [basic.lval]/11, [basic.types.general]/2 (S80): the bytes of a bit-field are not modelled
struct B { unsigned a : 3; };
int main() { B b{5}; return *static_cast<unsigned char*>(static_cast<void*>(&b)) == 5 ? 0 : 1; }
