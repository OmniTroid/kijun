// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (the object representation of a pointer, a pointer to member, a std::nullptr_t or a record of the dynamic type, which needs provenance) is not in the reference yet
// [basic.types.general]/4, DESIGN.md component 1's S80 entry (S85): byte 0 of an automatic constexpr object of a polymorphic
// class is a byte of its record of the dynamic type, which the folded form writes and the policy does not model (S85's first commit:
// before, such a byte was read as padding)
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { int k; constexpr P() : k(1) {} constexpr virtual int f() const { return k; } };
int main() { constexpr P p; return rd(&p) == 0 ? 7 : 8; }
