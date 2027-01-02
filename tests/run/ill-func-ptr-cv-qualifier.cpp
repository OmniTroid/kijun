// expect: ill-formed: line 3: a function type with a cv-qualifier-seq or a ref-qualifier shall appear only as
// [dcl.fct]/11 (S92): a cv-qualifier-seq on the function type of a pointer to function
int (*p)(int) const;
int main() { return 0; }
