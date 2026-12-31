// expect: exit 20
// [basic.types.general]/2 (S81): byte 0 of an S, whose first member is of an empty class, is that member's padding, zero for static
// storage duration; sizeof(S) is 2
struct E { };
struct S { E e; char c; };
S s{{}, 3};
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&s)) + 10 * sizeof(S); }
