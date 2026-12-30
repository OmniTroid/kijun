// expect: not in the reference yet
// [expr.delete]/2, [intro.object]/16 (S67): a delete-expression of operator new's result converted to int*: undefined whatever
// objects were created (no new-expression gave the pointer value), but the conversion, whose result implicit object creation
// chooses, stops first
int main() { delete static_cast<int*>(operator new(4)); return 0; }
