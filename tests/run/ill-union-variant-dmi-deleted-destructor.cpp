// expect: ill-formed
// [class.default.ctor]/2 (S60): a variant member with a default member initializer whose destructor is deleted makes the
// union's defaulted default constructor deleted
struct D { ~D() = delete; int v; };
union U { D d = {1}; int i; };
U* p;
int main() { U u; return 0; }
