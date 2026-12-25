// expect: not in the reference yet
// [class.dtor]/10: a virtual destructor
struct A { virtual ~A() {} };
int main() { A a; return 0; }
