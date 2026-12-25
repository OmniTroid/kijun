// expect: ill-formed
// [class.mem.general]/19: a virt-specifier-seq only in the declaration of a virtual member function
struct A { int f() override; };
int main() { return 0; }
