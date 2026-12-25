// expect: ill-formed
// [class.mem.general]/19: a virt-specifier-seq contains each virt-specifier at most once
struct B { virtual int f(); };
struct D : B { int f() override override; };
int main() { return 0; }
