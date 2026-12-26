// expect: terminate
// [expr.dynamic.cast]/10, [except.handle]/8: without <typeinfo>, the implementation still throws its
// std::bad_cast, which no handler matches
struct A { virtual ~A() {} };
struct B : A { };
int main() { A a; dynamic_cast<B&>(a); return 0; }
