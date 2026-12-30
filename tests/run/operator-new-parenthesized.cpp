// expect: exit 0
// [expr.call]/1, [over.call.func]/1 (S67): a parenthesized operator-function-id as the postfix-expression of a call
int main() { void* p = (operator new)(4); (::operator delete)(p); return 0; }
