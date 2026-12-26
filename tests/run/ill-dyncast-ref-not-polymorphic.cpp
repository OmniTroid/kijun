// expect: ill-formed
// [expr.dynamic.cast]/5: the operand of a cast that is not /3's or /4's is a glvalue of a polymorphic type
struct A { };
struct B : A { };
int main() { B b; A& a = b; dynamic_cast<B&>(a); return 0; }
