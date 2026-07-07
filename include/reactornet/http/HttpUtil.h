#pragma once

#include <string>
#include <string_view>

// HttpUtil：HTTP 服务器用到的一组无状态工具函数。
// 全部为纯函数（不持有状态、线程安全），集中处理字符串转换、
// MIME 类型识别、URL 编解码、路径安全校验和文件读取。
namespace HttpUtil
{

    // 返回 str 的全小写拷贝（不修改入参）。
    // 用于大小写不敏感的比较场景，例如文件扩展名、header 字段名的归一化。
    std::string toLowerCopy(std::string_view str);

    // 返回 HTTP 状态码对应的原因短语（reason phrase），如 200 -> "OK"、404 -> "Not Found"。
    // 用于拼装响应状态行。未收录的状态码统一返回 "Unknown"。
    // 返回的是静态字符串字面量，调用方无需管理其生命周期。
    const char* statusMessage(int statusCode);

    // 根据请求路径的扩展名推断 Content-Type（MIME 类型）。
    // 处理流程：先去掉 '?' 之后的查询串，再取最后一个 '.' 之后的扩展名（大小写不敏感）。
    // 覆盖常见的 html/css/js/json/txt 和 png/jpg/gif/svg/ico/pdf 等类型；
    // 无扩展名或未知扩展名时回退为 "application/octet-stream"（让浏览器按二进制流处理/下载）。
    std::string getContentType(std::string_view path);

    // 对 application/x-www-form-urlencoded 或 URL 中的百分号编码进行解码。
    // 遇到 '%' 时读取其后两位十六进制并还原为原始字节；其余字符原样拷贝。
    // 解码结果写入 output（函数内部会先 clear）。
    // 返回 false 表示输入非法：'%' 后不足两位字符，或那两位不是合法十六进制。
    // 返回 false 时 output 内容不完整，调用方不应使用（通常据此回 400 Bad Request）。
    // 注意：本函数不把 '+' 解释为空格，如需处理 form 表单的 '+' 须由调用方另行转换。
    bool urlDecode(std::string_view input, std::string& output);

    // 对输入做百分号编码，返回编码后的新字符串。
    // 未保留字符（RFC 3986 的 unreserved 集：字母、数字、'-' '_' '.' '~'）原样保留，
    // 其余字节一律编码为 "%XX"（大写十六进制）。
    // 是 urlDecode 的逆操作。
    std::string urlEncode(std::string_view input);

    // 校验请求路径是否安全，用于防御目录穿越（path traversal）攻击。
    // 校验规则：
    //   1. 路径非空且必须以 '/' 开头（拒绝相对路径）；先剥离 '?' 之后的查询串。
    //   2. 按 '/' 逐段扫描，用一个 depth 计数器跟踪当前目录深度：
    //        - 空段和 "." ：跳过（不改变深度）；
    //        - ".." ：若 depth 已为 0 则说明要跳出根目录，直接判定不安全返回 false；
    //                 否则 depth-1（回到上一级）；
    //        - 其他普通段：depth+1（进入下一级）。
    // 只要任一 ".." 试图退到根目录之上即拒绝，因此 "/a/b/../c" 合法、
    // 而 "/../etc/passwd"、"/a/../../etc" 会被拦截。
    // 返回 true 表示路径安全，false 表示应拒绝（通常回 403 Forbidden）。
    bool isSafePath(std::string_view path);

    // 以二进制方式读取整个文件到 output（函数内部会先 clear）。
    // 流程：打开文件 -> seek 到末尾取文件大小 -> 一次性 resize 后整体读入。
    // 二进制模式保证图片等非文本文件不被换行转换破坏；空文件是合法情况，返回 true。
    // 返回 false 表示：文件打不开、取大小失败，或实际读到的字节数与文件大小不符（读取不完整）。
    // 适用于中小体积的静态资源；超大文件会一次性载入内存，需由上层通过大小上限等策略约束。
    bool readFile(std::string_view path, std::string& output);
}