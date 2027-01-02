// expect: ill-formed: line 5: the member function 'sd' is deleted
// [dcl.fct.def.delete]/2 (S92): the address of a deleted static member function
struct S { static void sd() = delete; };
int main() {
  void (*q)() = &S::sd;
  return 0;
}
