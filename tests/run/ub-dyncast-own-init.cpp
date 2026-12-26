// expect: undefined: the operand of a dynamic_cast points to an object outside its lifetime that is not under construction or destruction [expr.dynamic.cast]/7, [basic.life]/7
// [expr.dynamic.cast]/7, [basic.life]/7: an object used in its own initializer, before its constructor
// began (MODEL.md 9.1)
struct A { virtual ~A() {} int a; A(void* p) : a(p != nullptr) {} };
int main() { A s(dynamic_cast<void*>(&s)); return 0; }
