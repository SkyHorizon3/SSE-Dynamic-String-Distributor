#pragma once
#include <atomic>
#include <cstdint>
#include <list>
#include <map>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace Refresh
{
	using ID = std::uint32_t;
	struct Change { ID id; bool loaded; };

	// Producers own no engine objects. Collapse multiple changes to the last
	// state, retaining event order among distinct references.
	class Events
	{
	public:
		void notify(ID id, bool loaded)
		{
			std::lock_guard lock(mutex);
			if (overflow)
				return;
			if (auto it = pending.find(id); it != pending.end()) {
				it->second->loaded = loaded;
				queue.splice(queue.end(), queue, it->second);
			} else if (queue.size() < 4096) {
				pending.emplace(id, queue.insert(queue.end(), { id, loaded }));
			} else {
				overflow = true;
			}
			work = true;
		}

		void clear()
		{
			std::lock_guard lock(mutex);
			queue.clear();
			pending.clear();
			work = overflow = false;
		}

		bool changed(ID id)
		{
			if (!work)
				return false;
			std::lock_guard lock(mutex);
			return overflow || pending.contains(id);
		}

		bool waiting() const { return work.load(); }

		bool pop(Change& result)
		{
			if (!work)
				return false;
			std::lock_guard lock(mutex);
			if (overflow || queue.empty())
				return false;
			result = queue.front();
			pending.erase(result.id);
			queue.pop_front();
			work = !queue.empty();
			return true;
		}

		bool needsRecovery()
		{
			if (!work)
				return false;
			std::lock_guard lock(mutex);
			if (!overflow)
				return false;
			pending.clear();
			queue.clear();
			work = overflow = false;
			return true;
		}

	private:
		std::atomic_bool work{};
		std::mutex mutex;
		std::list<Change> queue;
		std::unordered_map<ID, std::list<Change>::iterator> pending;
		bool overflow{};
	};

	// The translated field belongs to the target form. Preserve the last
	// observed reference for that target and fall back when it unloads.
	class ConditionalIndex
	{
		using Refs = std::list<ID>;
		struct Position { ID target; Refs::iterator pos; };
		std::map<ID, Refs> targets;
		std::unordered_map<ID, Position> positions;

	public:
		void erase(ID id)
		{
			auto i = positions.find(id);
			if (i == positions.end())
				return;
			auto t = targets.find(i->second.target);
			t->second.erase(i->second.pos);
			if (t->second.empty())
				targets.erase(t);
			positions.erase(i);
		}
		void track(ID id, ID target)
		{
			erase(id);
			auto& refs = targets[target];
			positions.emplace(id, Position{ target, refs.insert(refs.end(), id) });
		}
		void clear() { positions.clear(); targets.clear(); }
		bool contains(ID id) const { return positions.contains(id); }
		auto size() const { return targets.size(); }
		bool next(ID& cursor, ID& ref) const
		{
			auto i = targets.upper_bound(cursor);
			if (i == targets.end())
				return false;
			cursor = i->first;
			ref = i->second.back();
			return true;
		}
	};
}
