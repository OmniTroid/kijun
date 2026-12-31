// expect: exit 0
// [basic.types.general]/2, [intro.object]/8 (S81): the one byte of an object of an empty class is padding, zero for static storage
// duration
struct E { };
E e;
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&e)); }
