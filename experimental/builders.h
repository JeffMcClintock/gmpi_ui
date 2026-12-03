#pragma once
#include <limits>
#include <type_traits>
#include "./primatives.h"

// NOTE: This UI layer is a retained declarative builder. gmpi_form_builder views
// (e.g. TextLabelView) don't draw directly; they configure and assemble the
// actual drawable primitives that get rendered later.
// for the actual drawing, refer to the GMPI-UI framework (GmpiUiDrawing.h) and the Drawables in experimental/Drawables.h.
namespace gmpi::ui::builder
{
struct View;

template<typename T>
struct PointerSpan
{
	mutable T* first = {};
	mutable T* last = {};

	void clear() const
	{
		first = last = {};
	}

	bool empty() const
	{
		return first == nullptr;
	}

	explicit operator bool() const
	{
		return !empty();
	}

	void unlink() const
	{
		if (empty())
			return;

		auto* prev = first->peerPrev;
		prev->peerNext = last->peerNext;
		prev->peerNext->peerPrev = prev;
		clear();
	}

	void replace(
		T*& prev,
		const std::vector<std::unique_ptr<T>>& children
	) const
	{
		// Assumes any previous contents were already removed from the linked-list
		// by `unlink()`. Therefore when `children` is empty, we do nothing to the
		// linked-list (it should already be "papered over").
		assert(empty());
		if (children.empty())
		{
//			clear();
			return;
		}

		auto next = prev->peerNext;

		for (auto& c : children)
		{
			prev->peerNext = c.get();
			c->peerPrev = prev;
			prev = c.get();
		}

		prev->peerNext = next;
		next->peerPrev = prev;

		first = children.front().get();
		last = children.back().get();
	}
};


#if 0
class Builder
{
	std::vector< std::unique_ptr<View> >& result;
public:

	Builder(std::vector< std::unique_ptr<View> >& presult) : result(presult)
	{
		ThreadLocalCurrentBuilder = &result;
	}
	~Builder()
	{
		ThreadLocalCurrentBuilder = {};
	}

	/* weird compiler error
	std::vector< std::unique_ptr<View> >& getResult()
	{
		return result;
	}
	*/
};
#endif

struct ViewParent; // forward decl for parent back-pointer

struct View : public gmpi_forms::IObserver
{
	mutable bool dirty = true;
	ViewParent* parent = {}; // set by ViewParent::push_back; used to bubble dirtiness up the tree
	mutable PointerSpan<gmpi::forms::primitive::Visual> visuals;
	mutable PointerSpan<gmpi::forms::primitive::Interactor> mouseTargets;

	// TODO, could remove it and have linked-list own the primitives
	mutable gmpi::forms::primitive::Canvas children;

	mutable std::vector< std::unique_ptr<gmpi_forms::thing> > selfOwnedStates;

	virtual ~View() {}
	void clear2();

	virtual void doLayout() {}
	virtual void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const {}
	virtual gmpi::drawing::Rect getBounds() const { return {}; }
	virtual void setBounds(gmpi::drawing::Rect) {}

	// Reported intrinsic size for auto-sized layout slots. Default reads the current bounds,
	// which is appropriate for leaf views whose constructor encodes the desired dimensions.
	// Containers (e.g. Grid) override to compute from their children/spec.
	virtual float getDesiredWidth() const { return getWidth(getBounds()); }
	virtual float getDesiredHeight() const { return getHeight(getBounds()); }

	virtual bool RenderIfDirty(
		gmpi_forms::Environment* env,
		gmpi::forms::primitive::IVisualParent& parent,
		gmpi::forms::primitive::IMouseParent& mouseParent
	) const;
	// const because it writes `dirty`, which is already mutable, and reaches
	// the parent's flag through a pointer - neither needs a non-const `this`.
	// That matters for a widget whose Render() (which IS const) installs mouse
	// callbacks that mark the view dirty; ToggleSwitch installs its observer
	// from the constructor instead and so never needed it.
	void setDirty() const;
	void OnModelWillChange() override;
};


// replaced by State
#if 0

// abstract the act of using a value from somewhere on a Visual
template<typename T>
struct ValueObserver // : public gmpi_forms::IObserver
{
	View* view = {};

	virtual ~ValueObserver() {}
	void ObjectChanged()
	{
		view->setDirty();
	}

	virtual T get() = 0;
	virtual void set(T) = 0;
};

// just a simple value that never changes
template<typename T>
struct ValueObserverLiteral : public ValueObserver<T>
{
	T value;

	ValueObserverLiteral(T value, gmpi::ui::builder::View* pview) : value(value)
	{
		ValueObserver<T>::view = pview;
	}

	T get() override
	{
		return value;
	}
	void set(T) override
	{
		assert(false); // not settable
	}
};

// A value that is a member of a class that is observable
// deprecated, ref: gmpi_forms::StateRef
template<typename T>
struct ValueObserverLambda : public ValueObserver<T>
{
	std::function<T(void)> getfunc;
	std::function<void(T)> setfunc;

	ValueObserverLambda(
		gmpi::ui::builder::View* pview,
		std::function<T(void)> pget,
		std::function<void(T)> pset = {}
	) : getfunc(pget), setfunc(pset)
	{
		ValueObserver<T>::view = pview;
	}

	T get() override
	{
		return getfunc();
	}
	void set(T newval) override
	{
		assert(setfunc); // not settable?
		setfunc(newval);
	}
};

// A value that binds a State to anything else via the lambda.
// only supports notification from observer to state, not the other way around, so it's basically a one-way adapter.
struct StateBindBass
{
	virtual ~StateBindBass() = default;
};

template<typename T>
struct StateBinding : public StateBindBass
{
	gmpi_forms::State<T> value;
	std::function<void(T)> setfunc;

	StateBinding(
		T initialValue,
		std::function<void(T)> pset = {}
	) : setfunc(pset)
	{
		value.set(initialValue);

		value.addObserver([this]()
			{
				if (setfunc)
					setfunc(value.get());
			});
	}
};
#endif

struct Seperator : public View
{
	gmpi::drawing::Rect bounds;

	Seperator(gmpi::drawing::Rect pbounds) : bounds(pbounds)
	{
	}

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

struct RectangleView : public View
{
	gmpi::drawing::Rect bounds;
	gmpi::drawing::Color fillColor = gmpi::drawing::Colors::Black;
	gmpi::drawing::Color strokeColor = gmpi::drawing::Colors::White;

	RectangleView(gmpi::drawing::Rect pbounds, gmpi::drawing::Color pfill, gmpi::drawing::Color pstroke)
		: bounds(pbounds), fillColor(pfill), strokeColor(pstroke)
	{
	}

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

struct TextLabelView : public View
{
	gmpi::drawing::Rect bounds;
	bool rightAlign = false;
	mutable gmpi_forms::StateRef<std::string> text2;

	TextLabelView() = default;

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

struct TextEditView : public View
{
	gmpi::drawing::Rect bounds;
	mutable gmpi_forms::StateRef<std::string> text;
	bool rightAlign = false;
	bool multiLine = false;
	bool readOnly = false;
	bool mixed = false; // several values: shows "Multiple values" and edits from empty

	mutable gmpi::shared_ptr<gmpi::api::ITextEdit> textEdit;

	// when set, an entry goes here instead of to the State. The editor gets a copy of either, so a rebuild while it is open doesn't lose the entry.
	std::function <void(const std::string&)> validateAndSave;

	TextEditView(std::string path = {});

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

struct ComboBoxView : public View
{
	gmpi::drawing::Rect bounds;
	bool readOnly = false;
	bool mixed = false; // several values: shows "Multiple values"
	mutable gmpi_forms::StateRef<std::string> enum_list;
	mutable gmpi_forms::StateRef<int32_t> enum_value;

	mutable gmpi::shared_ptr<gmpi::api::IPopupMenu> combo;

	// when set, the id chosen goes here instead of to the State. The list gets a copy of either, so a rebuild while it is open doesn't lose the choice.
	std::function <void(int32_t)> validateAndSave;

	ComboBoxView()
	{
		enum_value.addObserver([this]()
			{
				setDirty();
			});
		enum_list.addObserver([this]()
			{
				setDirty();
			});
	}

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

// A tick box, filling its bounds.
struct TickBox : public View
{
	gmpi::drawing::Rect bounds;
	bool readOnly = false;
	bool mixed = false; // several values: shows a dash, and a click ticks
	mutable gmpi_forms::StateRef<bool> value;

	// when set, a click goes here instead of to the State.
	std::function <void(bool)> validateAndSave;

	TickBox()
	{
		value.addObserver([this]()
			{
				setDirty();
			});
	}

	TickBox(gmpi_forms::State<bool>& pvalue)
	{
		// hook up the 'ticked' state to the one provided.
		value.setSource(&pvalue);

		value.addObserver([this]()
			{
				setDirty();
			});
	}

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

// labled tickbox
struct ToggleSwitch : public View
{
	gmpi::drawing::Rect bounds;
	mutable gmpi_forms::StateRef<bool> value;
	mutable gmpi_forms::StateRef<std::string> text;

	// when set, a click goes here instead of to the State.
	std::function <void(bool)> validateAndSave;

	ToggleSwitch(
		std::string_view labelText,
		gmpi_forms::State<bool>& pvalue
	)
	{
		// manage the label-text state myself.
		auto label = std::make_unique<gmpi_forms::State<std::string>>();
		label->set(std::string(labelText));
		text.setSource(label.get());
		selfOwnedStates.push_back(std::move(label));

		// hook up the 'ticked' state to the one provided.
		value.setSource(&pvalue);

		value.addObserver([this]()
			{
				setDirty();
			});
	}

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

struct FileBrowseButtonView : public View
{
	gmpi::drawing::Rect bounds;
	mutable gmpi_forms::StateRef<std::string> value;
	mutable gmpi::shared_ptr<gmpi::api::IFileDialog> fileDialog; // needs to be kept alive, so it can be called async.

	// when set, the path picked goes here instead of to the State. The dialog gets a copy of either, so a rebuild while it is open doesn't lose the pick.
	std::function <void(const std::string&)> validateAndSave;

	// Which native dialog to open. The default suits the common case: naming an existing
	// file to read, where the file must exist and no overwrite warning makes sense.
	// Set it when the caller will WRITE the chosen file, so that a name which doesn't
	// exist yet can be typed, and picking an existing one warns before clobbering it.
	bool saveMode{};

	// File types offered, as {extension without the dot, description}. Empty: the current value's extension, then all files.
	std::vector<std::pair<std::string, std::string>> extensions;
	// Folder the dialog opens in when the current value names no file.
	std::string initialDirectory;

	FileBrowseButtonView(gmpi::drawing::Rect bounds) : bounds(bounds) {}

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

// A colour, filling its bounds. Clicking it opens the native colour picker.
struct ColorSwatchView : public View
{
	gmpi::drawing::Rect bounds;
	bool readOnly = false;
	bool mixed = false; // several values: shows a dash, and the picker opens on black
	mutable gmpi_forms::StateRef<gmpi::drawing::Color> value;
	mutable gmpi::shared_ptr<gmpi::api::IColorDialog> colorDialog; // kept alive for the async call

	// takes the colour picked, instead of a request to 'value'. The picker gets a copy of either, so a rebuild while it is open doesn't lose the pick.
	std::function<void(gmpi::drawing::Color)> validateAndSave;

	ColorSwatchView()
	{
		value.addObserver([this]()
			{
				setDirty();
			});
	}

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

// A push button: a caption, and something that happens when it is clicked.
//
// Generalised from FileBrowseButtonView below, which was the only
// button-shaped thing in this set - it already draws the rounded face with
// centred text and takes a click. What differs is that the caption is any
// string rather than a fixed ellipsis, the action is a callback rather than a
// file dialog, and it shows the two states a button is expected to: lit under
// the pointer, and pushed in while the mouse is down on it.
struct ButtonView : public View
{
	gmpi::drawing::Rect bounds;
	mutable gmpi_forms::StateRef<std::string> text;

	// Runs on pointer-UP, and only while the pointer is still over the button:
	// mouseList::onPointerUp hit-tests before delivering. That is what lets a
	// press be abandoned by dragging off it before releasing, which is what
	// every other button on the desktop does.
	std::function<void()> onClick;

	explicit ButtonView(gmpi::drawing::Rect bounds = {});
	ButtonView(std::string_view caption, gmpi::drawing::Rect bounds = {});

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}

	// Presentation state, not model: nothing observes it and nothing is laid
	// out from it, it only picks a fill colour. mutable because Render is const
	// and Render is what installs the callbacks that write these.
	mutable bool hovered = false;
	mutable bool pressed = false;

	// WinUI's AccentButtonStyle: the one default action on a page, filled with theme.accent.
	bool accent = false;

	bool enabled = true;  // false: greyed, and a click does nothing
	std::string toolTip;  // shown on a pause under it, enabled or not

protected:
	// its face, showing drawCaption's, lit under the pointer and pushed in while pressed. 'released' runs on a release over it, LAST.
	void renderButton(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas, std::function<void(gmpi::drawing::Rect absoluteBounds)> released) const;
	// what its face shows: the caption.
	virtual void drawCaption(gmpi::forms::primitive::Canvas& canvas, gmpi::drawing::Color color) const;
};

// A button that lists choices, bound as a combo box is: a click shows the list as a menu, the current choice ticked, and a choice is requested of the value.
struct MenuButtonView : public ButtonView
{
	mutable gmpi_forms::StateRef<std::string> enum_list; // "name=id,..."
	mutable gmpi_forms::StateRef<int32_t> enum_value;
	mutable gmpi::shared_ptr<gmpi::api::IPopupMenu> menu;

	using ButtonView::ButtonView;

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
};

// A determinate progress bar: a track with the accent filling 'fraction' (0..1) of it from the left.
struct ProgressBarView : public View
{
	gmpi::drawing::Rect bounds;
	mutable gmpi_forms::StateRef<float> fraction;

	explicit ProgressBarView(gmpi::drawing::Rect bounds = {});

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

// A row of page titles, one of them selected - the WinUI Pivot's header: the
// titles in large text at their natural widths, the selected one in control
// text over a short accent bar, the rest muted. Selecting one is the whole
// interface; what the page shows is the form's business (rebuild it from the
// bound index).
//
// The titles are measured when they are drawn, not here: a builder has no
// drawing factory. So the click target spans the strip and resolves which
// title it hit from the rectangles the last draw recorded - the strip is
// always drawn before it can be clicked.
struct TabBarView : public View
{
	gmpi::drawing::Rect bounds;
	std::vector<std::string> titles;
	mutable gmpi_forms::StateRef<int32_t> selected;

	// As ComboBoxView: when set, a click routes the chosen index here instead
	// of writing 'selected' directly.
	std::function<void(int32_t)> validateAndSave;

	TabBarView(std::vector<std::string> ptitles, gmpi::drawing::Rect pbounds);

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}

	int32_t titleAt(gmpi::drawing::Point p) const;

	// Written by the draw (see above); presentation state, like ButtonView's.
	mutable std::vector<gmpi::drawing::Rect> titleRects;
	mutable int32_t hovered = -1;
	mutable int32_t pressed = -1;
};

// A text label that shows a popup menu when clicked.
struct PopupMenuView : public View
{
	gmpi::drawing::Rect bounds;
	mutable gmpi_forms::StateRef<std::string> text2;
	mutable gmpi_forms::StateRef<std::string> menuItems; // comma-separated menu items, e.g. "Learn,Unlearn,Edit..."
	std::function<void(int32_t)> onItemSelected;
	mutable gmpi::shared_ptr<gmpi::api::IPopupMenu> popupMenu;

	PopupMenuView()
	{
		text2.addObserver([this]()
			{
				setDirty();
			});
	}

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;
	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

// CSS-like fractional unit for grid column/row sizing.
// Use in column_widths: { 20.f, fr(1), fr(2) } means "20px, 1fr, 2fr"
constexpr float fr(float n = 1.0f) { return -n; }

// Sentinel for column_widths/column_heights / Initializer::default_track_size meaning
// "ask the child for its desired dimension via View::getDesiredWidth/Height()".
// Detected at runtime via std::isinf.
constexpr float auto_size() { return std::numeric_limits<float>::infinity(); }

struct ViewParent
{
	enum class eAutoFlow
	{
		rows,
		columns
	};

	struct Initializer
	{
		float gap = 0.0f;
		float auto_rows = 0.0f;
		float auto_columns = 0.0f;
		eAutoFlow auto_flow = eAutoFlow::rows;
		std::vector<float> column_widths;	// positive = fixed px, negative = fractional (-1 = 1fr), auto_size() = ask child
		std::vector<float> column_heights;
		// fallback for tracks beyond column_widths/column_heights size. Default -1 = 1fr (matches
		// pre-existing behavior). Set to auto_size() to make every unspecified track ask its child.
		float default_track_size = -1.0f;
	};

	std::vector< std::unique_ptr<gmpi::ui::builder::View> > childViews;
	gmpi::drawing::Rect bounds{};
	Initializer spec;

	// "at least one descendant is dirty" — set by bubbling up from View::setDirty().
	// Starts true so the first render pass runs.
	mutable bool childDirty = true;

	// Non-null when this ViewParent is also a View (e.g. ScrollPortal, Grid). Null for Form.
	// Lets the setDirty() bubble walk up through dual-inheritance nodes without RTTI,
	// and terminate naturally at the root (Form).
	View* asView = {};

	ViewParent(Initializer init) : spec(init)
	{
	}
	ViewParent()
	{
	}

	void push_back(std::unique_ptr<gmpi::ui::builder::View> view)
	{
		view->parent = this;
		// New child starts dirty=true — bubble that up so ancestors don't skip us via childDirty fast-out.
		view->setDirty();
		childViews.push_back(std::move(view));
	}

	void clear()
	{
		// Removing children is itself a change — force a re-render pass so the caller
		// doesn't have to remember to mark the tree dirty manually.
		childDirty = true;
		childViews.clear();
	}

	void doChildLayout();
};

inline thread_local ViewParent* ThreadLocalCurrentBuilder = {};

// scene-builder object that constructs widgets by composing primitive drawable objects into a scene graph.
struct ScrollPortal : public View, public ViewParent
{
	struct ScrollInfo
	{
		float visibleLength;
		float contentLength;
		float thumbLength;
		float thumbPosition;
	};

	mutable gmpi::forms::primitive::Portal* portal = {};
	mutable gmpi::forms::primitive::MousePortal* mouseportal = {};
	mutable gmpi::forms::primitive::RoundedRectangle* scrollThumb = {};
	mutable gmpi::forms::primitive::RectangleMouseTarget* scrollThumbMouseTarget = {};
	mutable gmpi_forms::StateRef<float> scroll_state;

	gmpi::drawing::Rect bounds;
	std::string name; // optional suffix on the scroll-state key, lets multiple ScrollPortals coexist in one form

	ScrollPortal(gmpi::drawing::Rect pbounds, std::string pname = {}) : bounds(pbounds), name(std::move(pname))
	{
		asView = this;
	}

	ScrollInfo calcScrollBar() const;

	bool RenderIfDirty(
		gmpi_forms::Environment* env,
		gmpi::forms::primitive::IVisualParent& owner,
		gmpi::forms::primitive::IMouseParent& mouseParent
	) const override;

	void Render(gmpi_forms::Environment* env, gmpi::forms::primitive::Canvas& canvas) const override;

	void doLayout() override;

	gmpi::drawing::Rect getBounds() const override
	{
		return bounds;
	}
	void setBounds(gmpi::drawing::Rect newBounds) override
	{
		bounds = newBounds;
	}
};

} // namespace gmpi::ui::builder
