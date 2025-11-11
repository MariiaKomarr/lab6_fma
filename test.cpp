#include <iostream>
#include <coroutine>

// є co_return + цикл while(true)
void good_cor() {
    while (true) {
        co_return;
    }
}

// немає co_await/co_yield/co_return
void nor_fun() {
    while (true) {
        int x = 0;
        x++;
        if (x > 10) break;
    }
}

// є co_return, але немає нескінченного циклу
void no_good() {
    co_return;
}

int main() {
    return 0;
}