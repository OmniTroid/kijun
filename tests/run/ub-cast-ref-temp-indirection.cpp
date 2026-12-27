// expect: undefined: use of an object outside its lifetime [basic.life]
// [class.temporary]/6: `*&` is not among the forms of the list, so the reference does not extend the temporary, which
// is destroyed at the end of the full-expression
int main() { const int& r = *&static_cast<const int&>(1); return r; }
