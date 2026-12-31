// expect: exit 101
// [class.bit]/1, /2 (S81): an unnamed bit-field of width 2 between a (5, bits 0 to 2) and b (3, bits 5 to 7): its bits are padding
// bits, zero for static storage duration: 5 + 3 * 32
struct U { unsigned a : 3; unsigned : 2; unsigned b : 3; };
U u{5, 3};
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&u)); }
