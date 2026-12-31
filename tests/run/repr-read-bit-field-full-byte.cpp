// expect: exit 77
// [class.bit]/1 (S81): two bit-fields filling byte 0, a (5) in bits 0 to 2 and b (9) in bits 3 to 7: 5 + 9 * 8
struct C { unsigned a : 3, b : 5; };
C c{5, 9};
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&c)); }
