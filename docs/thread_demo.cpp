// Ví dụ nhỏ minh họa mutex bảo vệ biến counter khỏi cập nhật đồng thời.
#include <iostream>
#include <mutex>
#include <thread>

// Biến được hai worker cùng cập nhật nên mọi lần tăng phải được đồng bộ.
int counter = 0;
std::mutex mtx;

// Mỗi worker tăng counter 100000 lần; lock_guard tự mở khóa ở cuối mỗi vòng.
void worker() {
    for (int i = 0; i < 100000; ++i) {
        std::lock_guard<std::mutex> lock(mtx);
        ++counter;
    }
}

int main() {
    // Khởi chạy hai worker, join để chờ hoàn tất rồi in tổng 200000.
    std::thread t1(worker);
    std::thread t2(worker);

    t1.join();
    t2.join();

    std::cout << counter << std::endl;
}
