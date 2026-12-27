// expect: ill-formed
// [expr.const.cast]/3: const int S::* and long S::* are not similar
struct S { int a; };
int main() { const int S::* cpm = &S::a; long S::* q = const_cast<long S::*>(cpm); (void)q; }
