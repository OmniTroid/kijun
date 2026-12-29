// expect: ill-formed
// [class.default.ctor]/2 (S60): the same for a destructor that is inaccessible from the defaulted default constructor
struct D { int v; private: ~D() = default; };
union U { D d = {1}; int i; };
U* p;
int main() { U u; return 0; }
