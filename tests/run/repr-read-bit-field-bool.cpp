// expect: exit 5
// [class.bit]/1, [basic.fundamental]/10 (S81; DESIGN.md component 1: true is 1): a bool bit-field (true, bit 0) and an unsigned one
// (2, bits 1 and 2): 1 + 2 * 2
struct S { bool f : 1; unsigned g : 2; };
S s{true, 2};
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&s)); }
