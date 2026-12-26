// expect: ill-formed
// [expr.dynamic.cast]/5: to void* from a class that is not polymorphic
struct A { int a; };
int main() { A a; void* p = dynamic_cast<void*>(&a); return p != nullptr; }
