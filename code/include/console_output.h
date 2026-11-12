#pragma once

#include <cstddef>
#include <ostream>
#include <string>

namespace ledger {
namespace console {

// 初始化控制台编码。
// mode: auto / utf8 / gbk
// auto 在真实控制台中使用当前控制台代码页；输出被重定向时使用 UTF-8。
void init(const std::string& mode = "auto");

// 把内部 UTF-8 字符串转换为当前控制台输出编码。
std::string toConsole(const std::string& utf8);

// 把控制台输入编码转换为内部 UTF-8。
std::string fromConsole(const std::string& native);

// 带编码转换的输出流包装。界面层统一使用 console::out / console::err。
class Out {
public:
    explicit Out(bool error = false);

    Out& operator<<(const std::string& value);
    Out& operator<<(const char* value);

    template <std::size_t N>
    Out& operator<<(const char (&value)[N]) {
        return *this << std::string(value, N - 1);
    }

    Out& operator<<(char value);

    template <typename T>
    Out& operator<<(const T& value) {
        stream() << value;
        return *this;
    }

private:
    std::ostream& stream();

    bool error_;
};

extern Out out;
extern Out err;

}  // namespace console
}  // namespace ledger
