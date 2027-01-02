// expect: ill-formed: line 4: the allocated type of a new-expression shall be a complete object type, and a function type is none ([expr.new]/1)
// [expr.new]/1 (S93): a new-expression of a function type named by a typedef-name
typedef int F(int);
int main() { new F; return 0; }
