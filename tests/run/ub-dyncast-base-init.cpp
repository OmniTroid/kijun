// expect: undefined: a dynamic_cast performed before the mem-initializers for base classes have completed [class.base.init]/18
// [class.base.init]/18: a dynamic_cast whose operand refers to the object under construction during its
// ctor-initializer, before the mem-initializers for its base classes have completed (A's is not)
struct A { virtual ~A() {} A(void*) {} };
struct X { virtual ~X() {} };
struct D : X, A { D() : A(dynamic_cast<void*>(static_cast<X*>(this))) {} };
int main() { D d; return 0; }
