// expect: ill-formed
// [expr.const.cast]/3: const D* and B* are not similar; a const_cast does not convert to a base class
struct B {};
struct D : B {};
int main() { const D d{}; B* p = const_cast<B*>(&d); (void)p; }
