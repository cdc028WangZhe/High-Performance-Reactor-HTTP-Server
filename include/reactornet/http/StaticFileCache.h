#pragma once

#include "reactornet/common/LRUCache.hpp"

#include <string>
#include <cstddef>

class StaticFileCache
{
public:
    // 缓存文件的数据结构
    // 将文件内容和内容类型（MIME type）封装在一起
    struct CachedFile
    {
        // 文件内容，以字符串形式存储（适用于文本文件和二进制文件）
        std::string body;
        
        // 文件的内容类型（MIME type），如 "text/html", "image/jpeg", "application/json"
        std::string contentType;
    };

    // 构造函数
    // capacity: 缓存的最大容量（可以存储多少个文件）
    // 使用 explicit 防止隐式类型转换，增加代码安全性
    explicit StaticFileCache(std::size_t capacity);

    // 从缓存中获取文件
    // filePath: 文件的路径（如 "/index.html", "/css/style.css"）
    // file: 输出参数，用于返回找到的缓存文件
    // 返回值: 如果找到文件返回 true，否则返回 false
    bool get(const std::string& filePath, CachedFile& file);

    // 将文件添加到缓存中
    // filePath: 文件的路径（作为缓存键）
    // file: 要缓存的文件内容（包含 body 和 contentType）
    void put(const std::string& filePath, const CachedFile& file);

private:
    // 底层使用 LRU 缓存数据结构
    // 键为文件路径，值为 CachedFile 结构体
    // 当缓存满时，会自动移除最久未被访问的文件
    LRUCache<std::string, CachedFile> cache_;
};