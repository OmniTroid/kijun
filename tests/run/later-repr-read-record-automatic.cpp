// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (the object representation of a pointer, a pointer to member, a std::nullptr_t or a record of the dynamic type, which needs provenance) is not in the reference yet
// [basic.types.general]/4, DESIGN.md component 1's S80 entry (S85): byte 0 of an automatic object of a polymorphic class is a byte
// of its record of the dynamic type (the Itanium virtual table pointer), a pointer's byte, which the policy does not model. Before
// S85 the record's bytes were read as padding (S81), so the read was called erroneous: a false report
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { int k; P() : k(1) {} virtual int f() const { return k; } };
int main() { P p; return rd(&p) == 0 ? 7 : 8; }
