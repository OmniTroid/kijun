// expect: exit 0
// [intro.object]/16, [new.delete.array]/1 (S68): implicit object creation in storage operator new[] returned, deallocated by
// operator delete[]
int main() {
  int* q = static_cast<int*>(operator new[](3 * sizeof(int)));
  for (int i = 0; i < 3; ++i) q[i] = i + 1;
  int r = q[0] + q[1] + q[2];
  operator delete[](q);
  return r - 6;
}
