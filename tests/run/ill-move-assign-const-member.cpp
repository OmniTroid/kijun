// expect: ill-formed
// [class.copy.assign]/7 (S91): a defaulted move assignment operator of a class with a const member of non-class type is
// deleted, so no candidate; the implicit copy assignment operator is deleted by /2
struct S { const int k = 1; S& operator=(S&&) = default; };
int main() { S a, b; a = static_cast<S&&>(b); return 0; }
