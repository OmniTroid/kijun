// expect: exit 8
// [expr.static.cast]/5, [dcl.init.ref]/5.4.2: static_cast<const int&>(1) binds the invented reference to a temporary;
// its value read at once, and one extended by a reference variable ([class.temporary]/6, its example)
int main() { int a = static_cast<const int&>(1); const int& r = static_cast<const int&>(7); return a + r; }
