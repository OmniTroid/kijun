// expect: exit 77
// [class.bit]/1, [basic.indet]/1 (S81): byte 0 of an automatic C holds no padding bit, so its value is the bit-fields' whatever the
// padding of the bytes after it
struct C { unsigned a : 3, b : 5; };
int main() { C c{5, 9}; return *static_cast<unsigned char*>(static_cast<void*>(&c)); }
