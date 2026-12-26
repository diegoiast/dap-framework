// The program which the live tests debug

#include <cstdio>

int add(int a, int b) {
    int sum = a + b; // the breakpoint is here
    return sum;
}

int main() {
    int result = add(1, 2);
    std::printf("result %d\n", result);
    return result;
}
