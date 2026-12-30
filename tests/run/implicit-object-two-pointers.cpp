// expect: exit 0
// [intro.object]/13, /14 (S68): two pointers converted from operator new's result to int* and to float* before any access, of
// which only the float one is used: defined under the choice of a float, which the machine makes at the first access
int main() {
  void* p = operator new(8);
  int* q = static_cast<int*>(p);
  float* f = static_cast<float*>(p);
  *f = 1.5f;
  float r = *f;
  operator delete(p);
  return r == 1.5f && q != nullptr ? 0 : 1;
}
