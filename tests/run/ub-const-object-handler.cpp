// expect: undefined
// [dcl.type.cv]/4: a modification of a handler variable of type const int (not the exception object, which a reference to const would name)
int main() { try { throw 1; } catch (const int e) { const_cast<int&>(e) = 2; } return 0; }
