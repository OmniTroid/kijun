// expect: ill-formed
// [basic.def.odr]/8, /12, [class.virtual]/12: a virtual function that is not pure is odr-used and must
// be defined (no diagnostic is required; here an object of the class is created)
struct A { virtual int f(); };
int main() { A a; return 0; }
