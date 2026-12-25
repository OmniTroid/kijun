// expect: ill-formed
// [class.mem.general]/19: a virt-specifier-seq only in the first declaration
struct A { virtual int f(); };
int A::f() override { return 1; }
int main() { return 0; }
