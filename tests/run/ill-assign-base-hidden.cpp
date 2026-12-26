// expect: ill-formed
// [class.copy.assign]/8, [over.assign]/2 (note): without a using-declarator, the class's own declarations of
// operator= hide B's; d = b finds no viable operator (D's copy assignment operator takes const D&)
struct B { int v = 0; };
struct D : B { D& operator=(int) { return *this; } };
int main() { D d; B b; d = b; return 0; }
