// expect: exit 101
// [dcl.init.general]/9, /5 (S81): an automatic U value-initialized is zero-initialized, its padding bits (the unnamed bit-field's
// among them) zero, then a and b assigned
struct U { unsigned a : 3; unsigned : 2; unsigned b : 3; };
int main() { U u = U(); u.a = 5; u.b = 3; return *static_cast<unsigned char*>(static_cast<void*>(&u)); }
