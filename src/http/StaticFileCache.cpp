#include "reactornet/http/StaticFileCache.h"


     StaticFileCache::StaticFileCache(std::size_t capacity)
        : cache_(capacity)
    {
    }

    bool StaticFileCache::get(const std::string& filePath, CachedFile& file)
    {
        return cache_.get(filePath, file);
    }

    void StaticFileCache::put(const std::string& filePath, const CachedFile& file)
    {
        cache_.put(filePath, file);
    }
