#include "reactornet/http/HttpUtil.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <fstream>

namespace
{
    int hexValue(char ch)  
{  
    if (ch >= '0' && ch <= '9')  
    {  
        return ch - '0';  
    }  
  
    if (ch >= 'a' && ch <= 'f')  
    {  
        return ch - 'a' + 10;  
    }  
  
    if (ch >= 'A' && ch <= 'F')  
    {  
        return ch - 'A' + 10;  
    }  
  
    return -1;  
}
}

const char* HttpUtil::statusMessage(int statusCode) 
{
     switch (statusCode)
    {
    case 200:
        return "OK";
    case 201:
        return "Created";
    case 204:
        return "No Content";
    case 301:
        return "Moved Permanently";
    case 302:
        return "Found";
    case 304:
        return "Not Modified";
    case 400:
        return "Bad Request";
    case 403:
        return "Forbidden";
    case 404:
        return "Not Found";
    case 405:
        return "Method Not Allowed";
    case 413:
        return "Payload Too Large";
    case 500:
        return "Internal Server Error";
    case 501:
        return "Not Implemented";
    default:
        return "Unknown";
    }

}




std::string HttpUtil::toLowerCopy(std::string_view str)
{
    std::string result(str);
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    
    return result;
}

/**
 * @brief 根据文件路径获取对应的Content-Type
 * 
 * 该函数根据文件扩展名返回适当的HTTP Content-Type值。
 * 支持常见的文件类型，包括文本、图片、脚本等。
 * 
 * @param path 文件路径的字符串视图
 * @return 对应的Content-Type字符串
 * 
 * @note 如果文件没有扩展名或扩展名不被支持，返回"application/octet-stream"
 *       函数会自动移除URL中的查询参数（?后面的内容）
 *       扩展名比较时不区分大小写
 */
std::string HttpUtil::getContentType(std::string_view path)
{
    // 移除URL中的查询参数（?后面的内容）
    std::size_t queryPos = path.find('?');
    if (queryPos != std::string_view::npos)
    {
        path = path.substr(0, queryPos);
    }

    // 查找最后一个点号的位置，即文件扩展名的开始位置
    std::size_t dotPos = path.rfind('.');

    // 如果没有找到扩展名，返回默认的二进制流类型
    if (dotPos == std::string_view::npos)
    {
        return "application/octet-stream";
    }

    // 提取并转换为小写的扩展名
    std::string extension = toLowerCopy(path.substr(dotPos));

    // 根据扩展名返回对应的Content-Type
    if (extension == ".html" || extension == ".htm")
    {
        return "text/html; charset=utf-8";
    }
    if (extension == ".css")
    {
        return "text/css; charset=utf-8";
    }
    if (extension == ".js")
    {
        return "application/javascript; charset=utf-8";
    }
    if (extension == ".json")
    {
        return "application/json; charset=utf-8";
    }
    if (extension == ".txt")
    {
        return "text/plain; charset=utf-8";
    }
    if (extension == ".png")
    {
        return "image/png";
    }
    if (extension == ".jpg" || extension == ".jpeg")
    {
        return "image/jpeg";
    }
    if (extension == ".gif")
    {
        return "image/gif";
    }
    if (extension == ".svg")
    {
        return "image/svg+xml";
    }
    if (extension == ".ico")
    {
        return "image/x-icon";
    }
    if (extension == ".pdf")
    {
        return "application/pdf";
    }

    // 不支持的扩展名，返回默认的二进制流类型
    return "application/octet-stream";
}


/**
 * @brief 对URL进行编码
 * 
 * 该函数将字符串中的特殊字符转换为URL安全格式。
 * 遵循RFC 3986标准，保留字母、数字和特定字符不变，
 * 其他字符转换为%XX形式的十六进制编码。
 * 
 * @param input 要编码的字符串
 * @return URL编码后的字符串
 * 
 * @note 保留的字符包括：
 *       - 大小写字母：A-Z, a-z
 *       - 数字：0-9
 *       - 特殊字符：- _ . ~
 * 其他字符将被转换为%XX形式，其中XX是字符的十六进制ASCII码
 */
std::string HttpUtil::urlEncode(std::string_view input)
{
    // 十六进制字符表，用于将字节值转换为十六进制表示
    static constexpr char hex[] = "0123456789ABCDEF";

    // 预分配输出字符串的空间，最坏情况下每个字符可能变成3个字符
    std::string output;
    output.reserve(input.size() * 3);

    // 遍历输入字符串的每个字符
    for (unsigned char ch : input)
    {
        // 检查字符是否是需要保留的安全字符
        if ((ch >= 'A' && ch <= 'Z') ||    // 大写字母
            (ch >= 'a' && ch <= 'z') ||    // 小写字母
            (ch >= '0' && ch <= '9') ||    // 数字
            ch == '-' || ch == '_' ||      // 特殊字符
            ch == '.' || ch == '~')
        {
            // 保留字符不变，直接添加到输出
            output.push_back(static_cast<char>(ch));
        }
        else
        {
            // 非安全字符，转换为%XX形式
            output.push_back('%');           // 添加%前缀
            output.push_back(hex[ch >> 4]);  // 添加高4位的十六进制表示
            output.push_back(hex[ch & 0x0F]);// 添加低4位的十六进制表示
        }
    }
     
    return output;
}

/**
 * @brief 对URL进行解码
 * 
 * 该函数将URL编码的字符串解码为原始字符串。
 * 处理%XX格式的编码字符，将其转换为对应的ASCII字符。
 * 
 * @param input 要解码的URL编码字符串
 * @param output 解码后的结果字符串（输出参数）
 * @return 解码成功返回true，失败返回false
 * 
 * @note 失败的情况：
 *       - 编码格式不正确（如%后不是两个十六进制字符）
 *       - 十六进制字符无效
 * 
 * @example
 * urlDecode("%20", output)  // output变为" "
 */
bool HttpUtil::urlDecode(std::string_view input, std::string& output)
{
    // 清空输出字符串
    output.clear();
    // 预分配足够空间，提高性能
    output.reserve(input.size());

    // 遍历输入字符串
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        // 遇到%字符，表示这是一个编码字符
        if (input[i] == '%')
        {
            // 检查是否有足够的字符可以解码
            if (i + 2 >= input.size())
            {
                return false;  // 编码格式不完整
            }

            // 将%后的两个十六进制字符转换为对应的整数值
            int high = hexValue(input[i + 1]);
            int low = hexValue(input[i + 2]);

            // 检查十六进制字符是否有效
            if (high == -1 || low == -1)
            {
                return false;  // 无效的十六进制字符
            }

            // 将两个十六进制值合并成一个字节，并添加到输出
            output.push_back(static_cast<char>((high << 4) | low));
            // 跳过已处理的两个字符
            i += 2;
        }
        else
        {
            // 非编码字符，直接添加到输出
            output.push_back(input[i]);
        }
    }

    return true;  // 解码成功
}


/**
 * @brief 检查文件路径是否安全
 * 
 * 该函数验证文件路径是否安全，防止路径遍历攻击。
 * 检查内容包括：
 * - 路径不能为空
 * - 必须是绝对路径（以/开头）
 * - 不能包含"../"序列
 * - 不能以"/.."结尾
 * 
 * @param decodePath 要检查的解码后的文件路径
 * @return 路径安全返回true，不安全返回false
 * 
 * @note 该函数会自动移除路径中的查询参数（?之后的内容）
 *       路径中的"."会被忽略，表示当前目录
 *       路径中的".."会回退到上级目录，但不能超出根目录
 */
bool HttpUtil::isSafePath(std::string_view decodePath)
{
    // 检查路径是否为空
    if (decodePath.empty())
    {
        return false;
    }

    // 移除查询参数（?之后的内容）
    std::size_t queryPos = decodePath.find('?');
    if (queryPos != std::string_view::npos)
    {
        decodePath = decodePath.substr(0, queryPos);
    }
    
    // 检查路径是否为空或不是绝对路径
    if (decodePath.empty() || decodePath[0] != '/')
    {
        return false;
    }

    // 遍历路径的各个部分
    std::size_t pos = 1;
    int depth = 0;  // 路径深度计数器
     
    while (pos < decodePath.size())
    {
        // 查找下一个/分隔符
        std::size_t slash = decodePath.find('/', pos);
        
        std::string_view part;
        if (slash == std::string_view::npos)
        {
            // 最后一个路径部分
            part = decodePath.substr(pos);
            pos = decodePath.size();
        }
        else
        {
            // 中间的路径部分
            part = decodePath.substr(pos, slash - pos);
            pos = slash + 1;
        }   

        // 处理路径部分
        if (part.empty() || part == ".")
        {
            // 空部分或当前目录，跳过
            continue;
        }

        if (part == "..")
        {
            // 上级目录，减少深度
            if (depth == 0)
            {
                // 已经在根目录，不能再向上
                return false;
            }
            --depth;
            continue;
        }

        // 普通目录，增加深度
        ++depth;
     }
   
    // 所有检查通过，路径安全
    return true;
}

/**
 * @brief 读取整个文件内容到字符串
 * 
 * 该函数以二进制模式读取文件内容，并将其存储到字符串中。
 * 适用于读取文本文件和二进制文件。
 * 
 * @param filepath 要读取的文件路径
 * @param output 存储文件内容的字符串（输出参数）
 * @return 读取成功返回true，失败返回false
 * 
 * @note 文件以二进制模式打开，保持原始内容不变
 *       对于大文件，一次性读取可能会消耗大量内存
 *       函数会先清空output字符串，确保结果是干净的
 */
bool HttpUtil::readFile(std::string_view filepath, std::string& output)
{
    // 清空输出字符串
    output.clear();

    // 将string_view转换为string，因为ifstream需要string
    std::string path(filepath);
    // 以二进制模式打开文件
    std::ifstream file(path, std::ios::binary);

    // 检查文件是否成功打开
    if (!file.is_open())
    {
        return false;
    }

    // 将文件指针移动到末尾
    file.seekg(0, std::ios::end);
    // 获取文件大小
    std::streamoff filesize = file.tellg();

    // 检查文件大小是否有效
    if (filesize < 0)
    {
        return false;
    }

    // 将文件指针重置到开头
    file.seekg(0, std::ios::beg);

    // 根据文件大小调整输出字符串的大小
    output.resize(static_cast<std::size_t>(filesize));

    // 如果文件为空，直接返回成功
    if (filesize == 0)
    {
        return true;
    }

    // 读取文件内容到字符串
    file.read(output.data(), static_cast<std::streamsize>(filesize));

    // 检查是否读取了完整的文件
    return file.gcount() == filesize;
}
