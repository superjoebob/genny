#include "GennyUi.h"

#include "lib/cframe.h"
#include "lib/controls/coptionmenu.h"
#include "lib/platform/iplatformframe.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <mutex>
#include <poll.h>
#include <sstream>
#include <sys/types.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace GennyUi {

using namespace VSTGUI;

// ===========================================================================
// Run loop
// ===========================================================================
namespace {

class GennyRunLoop final : public X11::IRunLoop, public NonAtomicReferenceCounted
{
public:
	GennyRunLoop ()
	{
		if (pipe (wakeFds) == 0)
		{
			for (int i = 0; i < 2; ++i)
			{
				int flags = fcntl (wakeFds[i], F_GETFL, 0);
				if (flags >= 0)
					fcntl (wakeFds[i], F_SETFL, flags | O_NONBLOCK);
				int fdFlags = fcntl (wakeFds[i], F_GETFD, 0);
				if (fdFlags >= 0)
					fcntl (wakeFds[i], F_SETFD, fdFlags | FD_CLOEXEC);
			}
		}
	}

	~GennyRunLoop () override
	{
		stopThread ();
		for (int i = 0; i < 2; ++i)
		{
			if (wakeFds[i] >= 0)
				close (wakeFds[i]);
			wakeFds[i] = -1;
		}
	}

	void startThread ()
	{
		std::lock_guard<std::mutex> g (mutex);
		if (running || thread.joinable ())
			return;
		running = true;
		thread = std::thread ([this] () { threadFunc (); });
	}

	void stopThread ()
	{
		{
			std::lock_guard<std::mutex> g (mutex);
			running = false;
		}
		wake ();
		if (thread.joinable ())
		{
			if (thread.get_id () == std::this_thread::get_id ())
				thread.detach ();
			else
				thread.join ();
		}
	}

	void post (std::function<void ()> fn)
	{
		if (!fn)
			return;
		{
			std::lock_guard<std::mutex> g (mutex);
			tasks.push_back (std::move (fn));
		}
		wake ();
	}

	void postAndWait (std::function<void ()> fn)
	{
		if (!fn)
			return;
		if (thread.joinable () && thread.get_id () == std::this_thread::get_id ())
		{
			fn ();
			return;
		}
		std::mutex waitMutex;
		std::condition_variable waitCv;
		bool done = false;
		post ([&] () {
			fn ();
			{
				std::lock_guard<std::mutex> g (waitMutex);
				done = true;
			}
			waitCv.notify_all ();
		});
		std::unique_lock<std::mutex> lk (waitMutex);
		waitCv.wait (lk, [&] () { return done; });
	}

	bool isOnThread () const
	{
		std::lock_guard<std::mutex> g (threadIdMutex);
		return hasThreadId && uiThreadId == std::this_thread::get_id ();
	}

	// IRunLoop
	bool registerEventHandler (int fd, X11::IEventHandler* handler) override
	{
		if (!handler || fd < 0)
			return false;
		{
			std::lock_guard<std::mutex> g (mutex);
			handlers[fd] = handler;
		}
		wake ();
		return true;
	}

	bool unregisterEventHandler (X11::IEventHandler* handler) override
	{
		{
			std::lock_guard<std::mutex> g (mutex);
			for (auto it = handlers.begin (); it != handlers.end ();)
			{
				if (it->second == handler)
					it = handlers.erase (it);
				else
					++it;
			}
		}
		wake ();
		return true;
	}

	bool registerTimer (uint64_t intervalMs, X11::ITimerHandler* handler) override
	{
		if (!handler)
			return false;
		if (intervalMs == 0)
			intervalMs = 1;
		{
			std::lock_guard<std::mutex> g (mutex);
			auto now = std::chrono::steady_clock::now ();
			for (auto& t : timers)
			{
				if (t.handler == handler)
				{
					t.intervalMs = intervalMs;
					t.next = now + std::chrono::milliseconds (intervalMs);
					wake ();
					return true;
				}
			}
			timers.push_back ({intervalMs, handler, now + std::chrono::milliseconds (intervalMs)});
		}
		wake ();
		return true;
	}

	bool unregisterTimer (X11::ITimerHandler* handler) override
	{
		{
			std::lock_guard<std::mutex> g (mutex);
			timers.erase (std::remove_if (timers.begin (), timers.end (),
			                              [handler] (const TimerEntry& t) { return t.handler == handler; }),
			              timers.end ());
		}
		wake ();
		return true;
	}

private:
	struct TimerEntry
	{
		uint64_t intervalMs;
		X11::ITimerHandler* handler;
		std::chrono::steady_clock::time_point next;
	};

	std::mutex mutex;
	std::condition_variable cv;
	std::map<int, X11::IEventHandler*> handlers;
	std::vector<TimerEntry> timers;
	std::deque<std::function<void ()>> tasks;
	std::thread thread;
	mutable std::mutex threadIdMutex;
	std::thread::id uiThreadId;
	bool hasThreadId {false};
	std::atomic<bool> running {false};
	int wakeFds[2] {-1, -1};

	void wake ()
	{
		if (wakeFds[1] >= 0)
		{
			char c = 1;
			ssize_t r = write (wakeFds[1], &c, 1);
			(void)r;
		}
	}

	void drainWake ()
	{
		char buf[64];
		while (wakeFds[0] >= 0 && read (wakeFds[0], buf, sizeof (buf)) > 0)
		{
		}
	}

	void threadFunc ()
	{
		{
			std::lock_guard<std::mutex> g (threadIdMutex);
			uiThreadId = std::this_thread::get_id ();
			hasThreadId = true;
		}
		while (true)
		{
			// run queued tasks
			std::deque<std::function<void ()>> localTasks;
			{
				std::lock_guard<std::mutex> g (mutex);
				localTasks.swap (tasks);
			}
			for (auto& fn : localTasks)
				fn ();

			{
				std::lock_guard<std::mutex> g (mutex);
				if (!running && tasks.empty ())
					break;
			}

			// collect fds and compute timeout
			std::vector<std::pair<int, X11::IEventHandler*>> fdList;
			std::vector<struct pollfd> pfds;
			int timeout = -1;
			{
				std::lock_guard<std::mutex> g (mutex);
				if (!tasks.empty ())
					timeout = 0;
				auto now = std::chrono::steady_clock::now ();
				for (const auto& t : timers)
				{
					auto ms = std::chrono::duration_cast<std::chrono::milliseconds> (t.next - now).count ();
					if (ms < 0)
						ms = 0;
					if (timeout < 0 || ms < timeout)
						timeout = static_cast<int> (ms);
				}
				for (const auto& kv : handlers)
					fdList.push_back (kv);
			}

			pfds.reserve (fdList.size () + 1);
			pfds.push_back ({wakeFds[0], POLLIN, 0});
			for (const auto& kv : fdList)
				pfds.push_back ({kv.first, POLLIN, 0});

			int n = poll (pfds.data (), pfds.size (), timeout);
			if (n > 0)
			{
				if (pfds[0].revents & POLLIN)
					drainWake ();

				for (size_t i = 1; i < pfds.size (); ++i)
				{
					if (!(pfds[i].revents & (POLLIN | POLLHUP | POLLERR)))
						continue;
					X11::IEventHandler* handler = nullptr;
					{
						std::lock_guard<std::mutex> g (mutex);
						auto it = handlers.find (pfds[i].fd);
						if (it != handlers.end ())
							handler = it->second;
					}
					if (handler)
						handler->onEvent ();
				}
			}

			// fire due timers, one at a time (callbacks may register/unregister timers)
			while (true)
			{
				X11::ITimerHandler* handler = nullptr;
				{
					std::lock_guard<std::mutex> g (mutex);
					auto now = std::chrono::steady_clock::now ();
					for (auto& t : timers)
					{
						if (t.next <= now)
						{
							handler = t.handler;
							auto interval = std::chrono::milliseconds (t.intervalMs);
							t.next = now + interval;
							if (t.next <= now)
								t.next = now + std::chrono::milliseconds (1);
							break;
						}
					}
				}
				if (!handler)
					break;
				handler->onTimer ();
			}
		}
	}
};

class FunctionTimer final : public X11::ITimerHandler, public NonAtomicReferenceCounted
{
public:
	explicit FunctionTimer (std::function<void ()> cb) : callback (std::move (cb)) {}
	void onTimer () override
	{
		if (callback)
			callback ();
	}
	std::function<void ()> callback;
};

std::mutex gMutex;
SharedPointer<X11::IRunLoop> gRunLoop;
GennyRunLoop* gRunLoopRaw = nullptr;
int gEditorCount = 0;
std::map<uint64_t, std::pair<FunctionTimer*, SharedPointer<FunctionTimer>>> gFunctionTimers;
uint64_t gNextTimerId = 1;

} // namespace

void retainUi ()
{
	std::lock_guard<std::mutex> g (gMutex);
	if (gEditorCount++ == 0)
	{
		auto* rl = new GennyRunLoop ();
		gRunLoop = SharedPointer<X11::IRunLoop> (rl, false);
		gRunLoopRaw = rl;
		rl->startThread ();
	}
}

void releaseUi ()
{
	GennyRunLoop* rl = nullptr;
	{
		std::lock_guard<std::mutex> g (gMutex);
		if (gEditorCount > 0)
			--gEditorCount;
		if (gEditorCount == 0)
		{
			rl = gRunLoopRaw;
			gRunLoopRaw = nullptr;
		}
	}
	if (rl)
	{
		rl->stopThread ();
		std::lock_guard<std::mutex> g (gMutex);
		gFunctionTimers.clear ();
		gRunLoop = SharedPointer<X11::IRunLoop> ();
	}
}

void postToUi (std::function<void ()> fn)
{
	GennyRunLoop* rl = nullptr;
	{
		std::lock_guard<std::mutex> g (gMutex);
		rl = gRunLoopRaw;
	}
	if (rl)
		rl->post (std::move (fn));
}

void postToUiAndWait (std::function<void ()> fn)
{
	GennyRunLoop* rl = nullptr;
	{
		std::lock_guard<std::mutex> g (gMutex);
		rl = gRunLoopRaw;
	}
	if (rl)
		rl->postAndWait (std::move (fn));
	else
		fn ();
}

SharedPointer<X11::IRunLoop> getRunLoop ()
{
	std::lock_guard<std::mutex> g (gMutex);
	return gRunLoop;
}

bool isUiThread ()
{
	GennyRunLoop* rl = nullptr;
	{
		std::lock_guard<std::mutex> g (gMutex);
		rl = gRunLoopRaw;
	}
	return rl ? rl->isOnThread () : false;
}

void runOnUi (std::function<void ()> fn)
{
	if (!fn)
		return;
	GennyRunLoop* rl = nullptr;
	{
		std::lock_guard<std::mutex> g (gMutex);
		rl = gRunLoopRaw;
	}
	if (!rl)
	{
		fn ();
		return;
	}
	if (rl->isOnThread ())
		fn ();
	else
		rl->post (std::move (fn));
}

uint64_t addUiTimer (uint64_t intervalMs, std::function<void ()> callback)
{
	std::lock_guard<std::mutex> g (gMutex);
	if (!gRunLoopRaw)
		return 0;
	auto* timer = new FunctionTimer (std::move (callback));
	uint64_t id = gNextTimerId++;
	gFunctionTimers[id] = {timer, SharedPointer<FunctionTimer> (timer, false)};
	gRunLoopRaw->registerTimer (intervalMs, timer);
	return id;
}

void removeUiTimer (uint64_t id)
{
	std::lock_guard<std::mutex> g (gMutex);
	auto it = gFunctionTimers.find (id);
	if (it == gFunctionTimers.end ())
		return;
	if (gRunLoopRaw && it->second.first)
		gRunLoopRaw->unregisterTimer (it->second.first);
	gFunctionTimers.erase (it);
}

// ===========================================================================
// Context menus
// ===========================================================================
CPoint getMousePosition (CFrame* frame)
{
	CPoint pos (0, 0);
	if (!frame)
		return pos;
	if (auto* pf = frame->getPlatformFrame ())
	{
		CPoint p;
		if (pf->getCurrentMousePosition (p))
			pos = p;
		else
		{
			CPoint p2;
			if (frame->getCurrentMouseLocation (p2))
				pos = p2;
		}
	}
	return pos;
}

void showContextMenu (CFrame* frame, std::vector<MenuEntry> entries, std::function<void (int)> onSelect)
{
	if (!frame || entries.empty ())
		return;

	auto* menu = new COptionMenu ();
	SharedPointer<COptionMenu> guard (menu, false);
	for (const auto& e : entries)
	{
		if (e.separator)
		{
			menu->addSeparator ();
		}
		else
		{
			int flags = e.disabled ? CMenuItem::kDisabled : CMenuItem::kNoFlags;
			CMenuItem* item = menu->addEntry (UTF8String (e.title), -1, flags);
			if (item)
				item->setTag (e.id);
		}
	}
	if (menu->getNbEntries () == 0)
		return;

	CPoint pos = getMousePosition (frame);
	menu->popup (frame, pos, [guard, onSelect] (COptionMenu* m) {
		int32_t index = m->getCurrentIndex (true);
		int tag = 0;
		if (auto* item = m->getEntry (index))
			tag = item->getTag ();
		if (tag != 0 && onSelect)
			onSelect (tag);
	});
}

// ===========================================================================
// Modal text prompt (zenity / kdialog)
// ===========================================================================
namespace {

bool runProcessReadOutput (const std::vector<std::string>& args, std::string& output)
{
	int pipeFds[2];
	if (pipe (pipeFds) != 0)
		return false;

	pid_t pid = fork ();
	if (pid < 0)
	{
		close (pipeFds[0]);
		close (pipeFds[1]);
		return false;
	}
	if (pid == 0)
	{
		close (pipeFds[0]);
		dup2 (pipeFds[1], STDOUT_FILENO);
		close (pipeFds[1]);
		std::vector<char*> argv;
		argv.reserve (args.size () + 1);
		for (const auto& a : args)
			argv.push_back (const_cast<char*> (a.c_str ()));
		argv.push_back (nullptr);
		execvp (argv[0], argv.data ());
		_exit (127);
	}

	close (pipeFds[1]);
	char buf[512];
	ssize_t n;
	while ((n = read (pipeFds[0], buf, sizeof (buf))) > 0)
		output.append (buf, static_cast<size_t> (n));
	close (pipeFds[0]);

	int status = 0;
	while (waitpid (pid, &status, 0) < 0)
	{
		if (errno != EINTR)
			return false;
	}
	if (!WIFEXITED (status))
		return false;
	return WEXITSTATUS (status) == 0;
}

bool commandExists (const char* name)
{
	const char* pathEnv = getenv ("PATH");
	if (!pathEnv)
		return false;
	std::string paths (pathEnv);
	std::stringstream ss (paths);
	std::string dir;
	while (std::getline (ss, dir, ':'))
	{
		if (dir.empty ())
			continue;
		std::string full = dir + "/" + name;
		if (access (full.c_str (), X_OK) == 0)
			return true;
	}
	return false;
}

} // namespace

std::string promptText (const std::string& title, const std::string& initial, bool& ok)
{
	ok = false;
	std::string output;
	std::vector<std::string> args;

	if (commandExists ("zenity"))
	{
		args = {"zenity", "--entry", "--title=" + title, "--text=" + title,
		        "--entry-text=" + initial};
	}
	else if (commandExists ("kdialog"))
	{
		args = {"kdialog", "--title", title, "--inputbox", title, initial};
	}
	else
	{
		return std::string ();
	}

	if (!runProcessReadOutput (args, output))
		return std::string ();

	while (!output.empty () && (output.back () == '\n' || output.back () == '\r'))
		output.pop_back ();
	ok = true;
	return output;
}

// ===========================================================================
// Minimal INI reader (GetPrivateProfileStringA replacement)
// ===========================================================================
namespace {

struct IniEntry
{
	std::string key;
	std::string value;
};

std::vector<IniEntry> readIniSection (const char* section, const char* filename)
{
	std::vector<IniEntry> result;
	if (!filename || !section)
		return result;
	std::ifstream in (filename);
	if (!in)
		return result;

	std::string wanted = section;
	auto trim = [] (std::string s) {
		size_t a = s.find_first_not_of (" \t\r\n");
		if (a == std::string::npos)
			return std::string ();
		size_t b = s.find_last_not_of (" \t\r\n");
		return s.substr (a, b - a + 1);
	};

	bool inSection = false;
	std::string line;
	while (std::getline (in, line))
	{
		if (!line.empty () && line.back () == '\r')
			line.pop_back ();
		std::string t = trim (line);
		if (t.empty () || t[0] == ';' || t[0] == '#')
			continue;
		if (t.front () == '[')
		{
			auto end = t.find (']');
			if (end != std::string::npos)
			{
				std::string name = trim (t.substr (1, end - 1));
				inSection = (name == wanted);
			}
			continue;
		}
		if (!inSection)
			continue;
		auto eq = t.find ('=');
		if (eq == std::string::npos)
			continue;
		std::string key = trim (t.substr (0, eq));
		std::string value = trim (t.substr (eq + 1));
		if (value.size () >= 2 && ((value.front () == '"' && value.back () == '"') ||
		                           (value.front () == '\'' && value.back () == '\'')))
			value = value.substr (1, value.size () - 2);
		result.push_back ({key, value});
	}
	return result;
}

} // namespace

int getPrivateProfileString (const char* section, const char* key, const char* defaultVal,
                             char* out, int outSize, const char* filename)
{
	if (!out || outSize <= 0)
		return 0;
	out[0] = 0;
	if (!section || !filename)
	{
		if (defaultVal)
		{
			strncpy (out, defaultVal, static_cast<size_t> (outSize - 1));
			out[outSize - 1] = 0;
		}
		return static_cast<int> (strlen (out));
	}

	auto entries = readIniSection (section, filename);
	if (key == nullptr)
	{
		int pos = 0;
		for (const auto& e : entries)
		{
			int need = static_cast<int> (e.key.size ()) + 1;
			if (pos + need >= outSize)
				break;
			memcpy (out + pos, e.key.c_str (), e.key.size ());
			pos += static_cast<int> (e.key.size ());
			out[pos++] = 0;
		}
		if (pos < outSize)
			out[pos] = 0;
		return pos;
	}

	for (const auto& e : entries)
	{
		if (e.key == key)
		{
			strncpy (out, e.value.c_str (), static_cast<size_t> (outSize - 1));
			out[outSize - 1] = 0;
			return static_cast<int> (strlen (out));
		}
	}
	if (defaultVal)
	{
		strncpy (out, defaultVal, static_cast<size_t> (outSize - 1));
		out[outSize - 1] = 0;
	}
	return static_cast<int> (strlen (out));
}

} // namespace GennyUi
