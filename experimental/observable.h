#pragma once
#include <cassert>
#include <algorithm>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace gmpi_forms
{
template <typename T>
struct StateRef;

struct thing
{
	virtual ~thing() = default;
};

template <typename T>
struct State : public thing
{
private:
	T value = {};
	// model-side side-effect callbacks (e.g. mark-document-modified, notify views). add-only:
	// they live as long as the owning model object, which owns this State as a member.
	std::vector<std::function<void(void)>> observers;
	std::shared_ptr<State*> alive; // see requestLater(): nulled as this dies

public:
	// bound StateRefs (the view layer). auto-managed: a StateRef (un)registers itself via
	// setSource/release. Fired BEFORE 'observers' so cheap view refreshes (setDirty) run before
	// model side-effects that may rebuild (and thus destroy) those same views.
	std::vector<StateRef<T>*> watchers;

	State() = default;
	State(const T& initialValue) : value(initialValue) {}

	// A StateRef that outlives its State is a GUARANTEED use-after-free: its
	// destructor (or next setSource) calls release() on this object after it
	// is gone. Measured (TIDE BACKLOG E66): SettingsPane::reload() destroyed
	// its MIDI tick-box States while the old widget tree still held StateRefs
	// into them, and the crash surfaced two frames later inside the STL's
	// iterator machinery -- about as far from the cause as it could land.
	//
	// So death does both halves, deliberately in this order:
	//   ASSERT (Debug)  -- the owner broke the teardown contract (visuals
	//                      before states; ViewParent::clear()'s own comment
	//                      states it). The defect stays loud AT THE CAUSE.
	//   DETACH (always) -- null every surviving watcher's back-pointer, so a
	//                      Release build loses a notification instead of
	//                      corrupting the heap. Containment, not a licence:
	//                      the assert above is what keeps it from becoming
	//                      plaster over the root cause.
	~State()
	{
		assert(watchers.empty() && "a StateRef outlives this State - release the visuals BEFORE the states they point to");
		for (auto* w : watchers)
			w->state = nullptr;

		if (alive)
			*alive = nullptr;
	}

	void set(const T& v)
	{
		if(value == v)
			return;

		value = v;

		for (auto& c : watchers)
			c->onChanged();

		for (auto& o : observers)
			o();
	}

	void set(T&& v)
	{
		if (value == v)
			return;

		value = std::move(v);

		for (auto& c : watchers)
			c->onChanged();

		for (auto& o : observers)
			o();
	}

	State& operator=(const T& v)
	{
		set(v);
		return *this;
	}

	State& operator=(T&& v)
	{
		set(std::move(v));
		return *this;
	}

	const T& get() const
	{
		return value;
	}

	// a widget's entry. Stored here; a State that shows a model's value asks the model instead.
	virtual void request(const T& v)
	{
		set(v);
	}

	// an entry that comes later, perhaps after this State is gone: a picker answers when it closes.
	// Here a request() while this State lives. A State that shows a model's value may hand out what reaches the model.
	virtual std::function<void(const T&)> requestLater()
	{
		if (!alive)
			alive = std::make_shared<State*>(this);

		return [lives = std::weak_ptr<State*>(alive)](const T& v)
			{
				if (const auto self = lives.lock(); self && *self)
					(*self)->request(v);
			};
	}

	void release(StateRef<T>* s)
	{
		watchers.erase(
			std::remove_if(watchers.begin(), watchers.end(),
				[s](const auto* o) { return o == s; }),
			watchers.end());
	}

	explicit operator const T&() const
	{
		return value;
	}

	void addObserver(std::function<void(void)> callback)
	{
		observers.push_back(std::move(callback));
	}
};

// an observer of a state
template <typename T>
struct StateRef : public thing
{
	StateRef() = default;
	StateRef(State<T>* pstate) : state(pstate) {}
	~StateRef()
	{
		if (state)
			state->release(this);
	}

	const T& get() const
	{
		return state->get();
	}
	explicit operator const T& () const
	{
		return state->get();
	}

	// A StateRef shows a State, and never stores a value in it. A widget's entry goes to request(),
	// or to the widget's own 'validateAndSave' when it has one.
	void request(const T& v) const
	{
		if (state)
			state->request(v);
	}

	// see State::requestLater(). None while it shows no State.
	std::function<void(const T&)> requestLater() const
	{
		return state ? state->requestLater() : std::function<void(const T&)>{};
	}

	void addObserver(std::function<void(void)> callback)
	{
		callbacks.push_back(std::move(callback));
	}

	void onChanged()
	{
		for (auto& c : callbacks)
			c();
	}

	void setSource(State<T>* newStateHolder) {
		if (state)
			state->release(this);
		state = newStateHolder;
		if (state)
			state->watchers.push_back(this);
		if (owned && owned.get() != state)
			owned.reset();
	}

	// Shows a value no model owns, such as a field of an immutable document: the ref keeps a State
	// of its own. One-way: the value changes when the view is rebuilt with a new one.
	void own(T value)
	{
		auto s = std::make_shared<State<T>>(std::move(value));
		setSource(s.get());
		owned = std::move(s);
	}

	State<T>* getSource() const {
		return state;
	}

protected:
	// ~State() nulls this on any watcher that outlives it -- see there.
	friend struct State<T>;
	State<T>* state = {};
	std::shared_ptr<State<T>> owned; // see own(). Shared, so a copy of this ref keeps it alive too.
	std::vector < std::function<void(void)> > callbacks;
};
} // namespace gmpi_forms
