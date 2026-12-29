// expect: exit 1
// [class.default.ctor]/2, [class.dtor]/7 (S60): likewise for a destructor that is not accessible
struct D { private: ~D() = default; };
union U { D d; int i; };
int main() { U u; u.i = 1; return u.i; }
