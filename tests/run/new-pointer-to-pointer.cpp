// expect: exit 4
// [expr.new] (S63): an allocated type of pointer type, initialized by another new-expression's result
int main() { int** pp = new int*(new int(4)); int r = **pp; delete *pp; delete pp; return r; }
