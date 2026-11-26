#include "PatternScanner.hpp"

#include "Module.hpp"
#include "ModuleMgr.hpp"
#include "core/backend/PatternCache.hpp"

#include <algorithm>
#include <future>

namespace YimMenu
{
	PatternScanner::PatternScanner(const Module* module) :
	    m_Module(module),
	    m_Patterns()
	{
	}

	bool PatternScanner::Scan()
	{
		if (!m_Module || !m_Module->Valid())
			return false;

		bool scanSuccess = true;

		if (!ModuleMgr.IsManualMapped() && !m_Patterns.empty())
		{
			// A bounded worker set avoids creating one operating-system thread per signature.
			const auto hardwareThreads = std::max(1U, std::thread::hardware_concurrency());
			const auto workerLimit = std::min(8U, hardwareThreads);
			const auto workerCount = std::min<std::size_t>(m_Patterns.size(), workerLimit);
			std::atomic<std::size_t> nextPattern{};
			std::vector<std::future<bool>> jobs;
			jobs.reserve(workerCount);

			for (std::size_t worker = 0; worker < workerCount; ++worker)
			{
				jobs.emplace_back(std::async(std::launch::async, [this, &nextPattern] {
					bool workerSuccess = true;
					while (true)
					{
						const auto index = nextPattern.fetch_add(1, std::memory_order_relaxed);
						if (index >= m_Patterns.size())
							break;

						const auto& [pattern, func] = m_Patterns[index];
						if (!ScanInternal(pattern, func))
							workerSuccess = false;
					}
					return workerSuccess;
				}));
			}

			for (auto& job : jobs)
				scanSuccess &= job.get();
		}
		else
		{
			// Spawning threads can fail while manually mapped, so scan those modules serially.
			for (const auto& [pattern, func] : m_Patterns)
				scanSuccess = scanSuccess && ScanInternal(pattern, func);
		}

		return scanSuccess;
	}

	bool PatternScanner::ScanInternal(const IPattern* pattern, PatternFunc func) const
	{
		const auto signature = pattern->Signature();

		if (PatternCache::IsInitialized())
		{
			const auto cacheHash = pattern->Hash().Update(m_Module->Size());
			const auto offset = PatternCache::GetCachedOffset(cacheHash);
			if (offset.has_value() && offset.value() >= 0)
			{
				const auto cachedOffset = static_cast<std::uintptr_t>(offset.value());
				if (cachedOffset <= m_Module->Size() && signature.size() <= m_Module->Size() - cachedOffset)
				{
					const auto cachedAddress = m_Module->Base() + cachedOffset;
					const auto* cachedBytes = reinterpret_cast<const std::uint8_t*>(cachedAddress);
					bool cachedPatternMatches = true;
					for (std::size_t index = 0; index < signature.size(); ++index)
					{
						if (signature[index] && signature[index].value() != cachedBytes[index])
						{
							cachedPatternMatches = false;
							break;
						}
					}

					if (cachedPatternMatches)
					{
						LOGF(INFO, "Using cached pattern [{}] : [{:X}] [Hash(): {:X}]", pattern->Name(), cachedAddress, cacheHash.m_Hash);
						std::invoke(func, cachedAddress);
						return true;
					}
				}

				LOGF(WARNING, "Cached pattern [{}] is stale or out of bounds; rescanning", pattern->Name());
			}
		}

		for (auto i = m_Module->Base(); i < m_Module->End(); ++i)
		{
			if (signature.size() + i > m_Module->End())
				break;

			const auto instruction = reinterpret_cast<std::uint8_t*>(i);
			bool found = true;
			for (std::size_t instructionIdx = 0; instructionIdx < signature.size(); ++instructionIdx)
			{
				if (signature[instructionIdx] && signature[instructionIdx].value() != instruction[instructionIdx])
				{
					found = false;
					break;
				}
			}

			if (found)
			{
				LOG(INFO) << "Found pattern [" << pattern->Name() << "] : [" << HEX(i) << "]";

				std::invoke(func, i);

				if (PatternCache::IsInitialized())
				{
					PatternCache::UpdateCachedOffset(pattern->Hash().Update(m_Module->Size()), i - m_Module->Base());
				}

				return true;
			}
		}

		LOG(WARNING) << "Failed to find pattern [" << pattern->Name() << "]";
		return false;
	}
}