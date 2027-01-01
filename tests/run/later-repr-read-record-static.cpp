// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (the object representation of a pointer, a pointer to member, a std::nullptr_t or a record of the dynamic type, which needs provenance) is not in the reference yet
// [basic.types.general]/4, DESIGN.md component 1's S80 entry (S85): byte 0 of a constant-initialized object of a polymorphic class
// with static storage duration is a byte of its record of the dynamic type, a pointer's. Before S85 it was read as padding, zero
// (exit 7), where Clang 21 and GCC 16 read the low byte of the virtual table's address (exit 8)
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { int k; constexpr P() : k(1) {} constexpr virtual int f() const { return k; } };
constexpr P p;
int main() { return rd(&p) == 0 ? 7 : 8; }
