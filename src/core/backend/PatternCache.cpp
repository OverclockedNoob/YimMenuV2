#include "PatternCache.hpp"

#include "core/filemgr/FileMgr.hpp"

namespace YimMenu
{
	std::optional<int> PatternCache::GetCachedOffsetImpl(PatternHash hash)
	{
		std::lock_guard lock(m_Mutex);
		if (auto it = m_Data.find(hash.GetHash()); it != m_Data.end())
			return it->second;

		return std::nullopt;
	}

	void PatternCache::UpdateCachedOffsetImpl(PatternHash hash, int offset)
	{
		std::lock_guard lock(m_Mutex);
		m_Data[hash.GetHash()] = offset;
	}

	void PatternCache::InitImpl()
	{
		std::lock_guard lock(m_Mutex);

		auto file = FileMgr::GetProjectFile("./pattern_cache.bin");
		if (file.Exists())
		{
			std::ifstream stream(file.Path(), std::ios_base::binary);
			if (!stream)
			{
				LOG(WARNING) << "Could not read pattern cache; starting with an empty cache";
			}
			else
			{
				while (stream.peek() != std::ifstream::traits_type::eof())
				{
					std::uint64_t hash{};
					int offset{};

					if (!stream.read(reinterpret_cast<char*>(&hash), sizeof(hash))
					    || !stream.read(reinterpret_cast<char*>(&offset), sizeof(offset))
					    || offset < 0)
					{
						LOG(WARNING) << "Pattern cache is truncated or invalid; discarding cached offsets";
					m_Data.clear();
					break;
					}

					m_Data.emplace(hash, offset);
				}
			}
		}

		m_Initialized = true;
	}

	void PatternCache::UpdateImpl()
	{
		std::lock_guard lock(m_Mutex);

		auto file = FileMgr::GetProjectFile("./pattern_cache.bin");
		std::ofstream stream(file.Path(), std::ios_base::binary);

		for (auto& [h, offset] : m_Data)
		{
			auto hash = h;
			stream.write(reinterpret_cast<char*>(&hash), sizeof(hash));
			stream.write(reinterpret_cast<char*>(&offset), sizeof(offset));
		}
	}
}