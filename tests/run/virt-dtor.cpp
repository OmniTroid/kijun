// expect: exit 0
// [class.dtor]/11: a virtual destructor; it is not trivial (/8), and the class is polymorphic
// ([class.virtual]/1)
struct A { virtual ~A() {} };
int main() { A a; return 0; }
