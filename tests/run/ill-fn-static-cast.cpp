// expect: ill-formed: line 4: a static_cast to a function type, which no conversion of [expr.static.cast] gives ([expr.static.cast]/6)
// [expr.static.cast]/6 (S93; before, "expected '>'"): a static_cast whose type-id is a function type
int g(int x) { return x; }
int main() { static_cast<int(int)>(g); return 0; }
