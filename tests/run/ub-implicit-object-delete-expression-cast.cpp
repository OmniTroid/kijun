// expect: undefined
// [expr.delete]/2, [intro.object]/16 (S68): a delete-expression of operator new's result converted to int*: whatever objects
// implicit object creation created in the storage, none was created by a new-expression, so the pointer value did not result from
// a previous non-array new-expression: undefined under every choice
int main() { delete static_cast<int*>(operator new(4)); return 0; }
