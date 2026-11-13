#pragma once

#include <string>
#include <string_view>

namespace ledger::presentation {

// 界面层只依赖这个接口，便于以后替换成 GUI 或脚本化测试。
class ConsoleIO {
public:
    virtual ~ConsoleIO() = default;

    virtual void write(std::string_view text) = 0;
    virtual void writeLine(std::string_view text) = 0;
    virtual std::string readLine(std::string_view prompt) = 0;
    virtual std::string readPassword(std::string_view prompt) = 0;
    virtual bool eof() const = 0;
};

class StdConsoleIO : public ConsoleIO {
public:
    enum class Encoding {
        Auto,
        Utf8,
        Gbk,
    };

    explicit StdConsoleIO(Encoding encoding = Encoding::Auto);

    void write(std::string_view text) override;
    void writeLine(std::string_view text) override;
    std::string readLine(std::string_view prompt) override;
    std::string readPassword(std::string_view prompt) override;
    bool eof() const override { return eof_; }

private:
    std::string toConsole(std::string_view utf8) const;
    std::string fromConsole(std::string_view native) const;

    int outputCodePage_ = 65001;
    int inputCodePage_ = 65001;
    bool eof_ = false;
};

}  // namespace ledger::presentation
