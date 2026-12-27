// expect: ill-formed
// [class.copy.assign]/7: a class with a non-static data member of a type alias of a const-qualified type
// has a deleted implicit copy assignment operator
typedef const int CI;
struct S { CI m; int n; };
int main() { S a{1, 2}, b{3, 4}; a = b; return 0; }
