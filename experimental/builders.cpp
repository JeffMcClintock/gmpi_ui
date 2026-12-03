#include <algorithm>
#include <filesystem>
#include "builders.h"
#include "forms.h"
#include "enum_list.h"
#include "theme.h"

using namespace gmpi::forms;

namespace gmpi::ui::builder
{
namespace
{
// What an editor shows for a selection whose values differ: muted italic, so no value can be mistaken for it.
constexpr const char* multipleValues = "Multiple values";

primitive::TextBoxStyle* multipleValuesStyle(const ColorTheme& theme)
{
	auto style = new primitive::TextBoxStyle(theme.labelText, gmpi::drawing::Colors::TransparentBlack);
	style->fontStyle = gmpi::drawing::FontStyle::Italic;
	return style;
}
} // namespace

void ViewParent::doChildLayout()
{
	for (auto& child : childViews)
		child->doLayout();
}


void TextLabelView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();
	gmpi::drawing::Rect textBoxArea = getBounds();

	// default text style
	auto style = new primitive::TextBoxStyle(theme.labelText, gmpi::drawing::Colors::TransparentBlack);
	style->bodyHeight = getHeight(textBoxArea) * 0.8f;
	style->textAlignment = (int)(rightAlign ? gmpi::drawing::TextAlignment::Trailing : gmpi::drawing::TextAlignment::Leading);
	canvas.add(style);

	// The text is top-aligned and clipped to its box, and at this body height the line box
	// slightly exceeds the row — so extend the bottom to give the font's descenders (g, y, p)
	// room instead of clipping them at the cell edge. (Mirrors TickBox's glyph handling below.)
	textBoxArea.bottom += 0.35f * getHeight(textBoxArea);

	// Draw the text
	auto tbox = new primitive::TextBox(style, textBoxArea, text2.get());

	canvas.add(
		tbox
	);
}

TextEditView::TextEditView(/*gmpi_forms::Environment* env,*/ std::string path)
{
	text.addObserver([this]()
		{
			setDirty();
		}
	);
	//	env->reg(&text, path + "/textEdit");
	//	model = std::make_shared<TextLabelModel>(patch);
//	_RPT0(0, "TextEditView\n");
}

void TextEditView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();

	// Add a text box.
	gmpi::drawing::Rect textBoxArea = getBounds();
	textBoxArea.left += editor_padding;
	textBoxArea.right -= editor_padding;

	// default text style
	auto style = new primitive::TextBoxStyle(
		theme.controlText
		, gmpi::drawing::Colors::TransparentBlack
	);
	style->textAlignment = (multiLine ? (int)gmpi::api::TextMultilineFlag::MultiLine : 0) | (int)(rightAlign ? gmpi::drawing::TextAlignment::Trailing : gmpi::drawing::TextAlignment::Leading);

	canvas.add(style);

	// background rectangle
	if(!readOnly)
	{
		auto style2 = new primitive::ShapeStyle();
		style2->strokeColor = gmpi::drawing::Colors::TransparentBlack;
		style2->fillColor = theme.controlBackground;
		constexpr float radius = 4.f;

		canvas.add(style2);

		auto backGroundRect = new primitive::RoundedRectangle(style2, getBounds(), radius, radius);
		canvas.add(backGroundRect);
	}

	if (mixed)
	{
		style = multipleValuesStyle(theme);
		style->textAlignment = (int)(rightAlign ? gmpi::drawing::TextAlignment::Trailing : gmpi::drawing::TextAlignment::Leading);
		canvas.add(style);
	}

	// Draw the text
	auto tbox = new primitive::TextBox(style, textBoxArea, mixed ? multipleValues : text.getSource() ? text.get() : "!!!");

	canvas.add(
		tbox
	);

	// Clicking over the textLabel brings up a native text-entry box
	if(!readOnly)
	{
		auto clickDetector = new primitive::RectangleMouseTarget(getBounds());
		canvas.add(clickDetector);

		const auto textRect = clickDetector->bounds;

		clickDetector->onPointerDown_callback = [this, env, tbox](const primitive::PointerEvent*)
			{
				const int32_t flags =
					  (multiLine ? (int32_t) gmpi::api::TextMultilineFlag::MultiLine : 0)
					| (rightAlign ? (int32_t)gmpi::drawing::TextAlignment::Trailing : (int32_t)gmpi::drawing::TextAlignment::Leading);

				// account for scrolling
				auto textboxrect = transformRect(tbox->parent->getTransform(), bounds);
				if(multiLine)
					textboxrect.bottom += getHeight(textboxrect);

				// creat text-editor
				gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
				env->dialogHost->createTextEdit(&textboxrect, unknown.put());
				textEdit = unknown.as<gmpi::api::ITextEdit>();

				if (!textEdit)
					return;

				// TODO: !!! set font (at least height).
				textEdit->setAlignment(flags);
				textEdit->setText(mixed ? "" : tbox->text.c_str());

				// it answers when the edit ends, perhaps after a rebuild: it gets what outlives this box.
				std::function<void(const std::string&)> commit = validateAndSave;
				if (!commit)
					commit = text.requestLater();

				textEdit->showAsync(
					new gmpi::sdk::TextEditCallback
					(
						[commit = std::move(commit)](const std::string& newValue)
						{
							if (commit)
								commit(newValue);
						}
					)
				);
			};
	}
}

void RectangleView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	auto style2 = new primitive::ShapeStyle();
	style2->fillColor = fillColor;
	style2->strokeColor = strokeColor;

	canvas.add(style2);

	canvas.add(new primitive::Rectangle(style2, getBounds()));
}

void Seperator::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();
	auto style2 = new primitive::ShapeStyle();
	style2->strokeColor = gmpi::drawing::Colors::TransparentBlack;
	style2->fillColor = theme.separator;

	canvas.add(style2);

	auto r = getBounds();
	r.top = 0.5f * (r.top + r.bottom);
	r.bottom = r.top + 1;

	auto thinLine = new primitive::Rectangle(style2, r);
	canvas.add(thinLine);
}

void ComboBoxView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();
	gmpi::drawing::Rect comboBoxArea = getBounds();
	comboBoxArea.left += editor_padding;
	comboBoxArea.right -= editor_padding;

	// default text style
	auto style = new primitive::TextBoxStyle(
		theme.controlText
		, gmpi::drawing::Colors::TransparentBlack
	);
	canvas.add(style);

	// background rectangle
	if(!readOnly)
	{
		auto style2 = new primitive::ShapeStyle();
		style2->strokeColor = gmpi::drawing::Colors::TransparentBlack;
		style2->fillColor = theme.controlBackground;
		constexpr float radius = 4.f;

		canvas.add(style2);

		auto backGroundRect = new primitive::RoundedRectangle(style2, getBounds(), radius, radius);
		canvas.add(backGroundRect);
	}

	// Draw the text
	// get the text for the current value of the enum.
	const auto enum_str = mixed ? std::string(multipleValues) : enumListLookupId(enum_list.get(), enum_value.get()).text;
	
	auto textArea = comboBoxArea;
	const auto symbol_width = 0.7f * getHeight(comboBoxArea);
	textArea.right -= symbol_width;

	auto textStyle = style;
	if (mixed)
	{
		textStyle = multipleValuesStyle(theme);
		canvas.add(textStyle);
	}
	auto tbox = new primitive::TextBox(textStyle, textArea, enum_str);

	canvas.add(
		tbox
	);

	if(!readOnly)
		{
		// draw a drop-down symbol
		{
			auto symbolArea = comboBoxArea;
			symbolArea.left = symbolArea.right - symbol_width;
			symbolArea.top -= 4; // else too low

			auto tbox2 = new primitive::TextBox(style, symbolArea, "\xE2\x8C\x84"); // unicode 'down arrowhead'

			canvas.add(
				tbox2
			);
		}

		// Clicking over the textLabel brings up a native combo box
		auto clickDetector = new primitive::RectangleMouseTarget(comboBoxArea);
		{
			canvas.add(clickDetector);

			const auto textRect = clickDetector->bounds;

			clickDetector->onPointerDown_callback = [this, tbox, env](const primitive::PointerEvent*)
				{
					// account for scrolling
					const auto absoluteBounds = transformRect(tbox->parent->getTransform(), bounds);

					// create combo-box
					gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
					env->dialogHost->createPopupMenu(&absoluteBounds, unknown.put());
					combo = unknown.as<gmpi::api::IPopupMenu>();

					if(!combo)
						return;

					// TODO: !!! set font (at least height).
					combo->setAlignment((int32_t)gmpi::drawing::TextAlignment::Leading);

					// it answers when it closes, perhaps after a rebuild: it gets what outlives this box, and the list it shows.
					std::function<void(int32_t)> commit = validateAndSave;
					if (!commit)
						commit = enum_value.requestLater();

					// Single per-item callback shared across all items: only the chosen item's callback fires.
					gmpi::shared_ptr<gmpi::api::IUnknown> callback;
					callback.attach(new gmpi::sdk::PopupMenuCallback(
						[env, menu = combo.get(), shown = enum_list.get(), commit = std::move(commit)](int32_t selectedIndex)
						{
							env->popupInUse = menu; // the choice may rebuild the view: the list outlasts its callback. Not owned here, which would be a cycle.

							if (commit)
								commit(enumListLookupIndex(shown, selectedIndex).id);
						}
					));

					// populate combo
					constexpr int32_t flags{};
					for(auto& [index, id, text] : parseEnumList(enum_list.get()))
					{
						combo->addItem(text.c_str(), index, flags, callback.get());
					}

					combo->showAsync();
				};
		}
	}
}

void TickBox::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();

	const auto box = getBounds();

	// Mac CoreText can fail to render when the text box is too small.
	// Use a slightly larger rect than the visible background; symmetric
	// horizontal padding keeps the centred glyph over the tickbox, and
	// extending only the bottom preserves its top-aligned vertical position.
	gmpi::drawing::Rect textBoxArea = box;
	textBoxArea.left   -= 6.f;
	textBoxArea.right  += 6.f;
	textBoxArea.bottom += 8.f;

	// default text style
	auto style = new primitive::TextBoxStyle(
		theme.controlText
		, gmpi::drawing::Colors::TransparentBlack
	);
	style->textAlignment = (int)gmpi::drawing::TextAlignment::Center;

	canvas.add(style);

	// background rectangle
	{
		auto style2 = new primitive::ShapeStyle();
		style2->strokeColor = theme.separator; // an empty box shows on a page of its own colour
		style2->fillColor = theme.controlBackground;
		constexpr float radius = 4.f;

		canvas.add(style2);

		auto backGroundRect = new primitive::RoundedRectangle(style2, box, radius, radius);
		canvas.add(backGroundRect);
	}

	// Draw the text
	const char* text = mixed ? "\xE2\x80\x93" : value.get() ? "\xE2\x9C\x93" : " "; // en dash, tick

	auto textbox = new primitive::TextBox(style, textBoxArea, text);

	canvas.add(textbox);

	// Clicking toggles the value
	if(!readOnly)
	{
		auto clickDetector = new primitive::RectangleMouseTarget(textBoxArea);
		{
			canvas.add(clickDetector);

			clickDetector->onPointerDown_callback = [this, clickDetector](const primitive::PointerEvent*)
				{
					if(validateAndSave)
						validateAndSave(mixed || !value.get());
					else
						value.request(mixed || !value.get());
				};

			// don't work?
			//clickDetector->onPointerUp_callback = [this, clickDetector](gmpi::drawing::Point)
			//	{
			//		value.set()(!value.get());
			//	};
		}
	}
}

void ToggleSwitch::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();
	gmpi::drawing::Rect lableArea = getBounds();
	lableArea.right -= getHeight(lableArea) + 3.f;
	gmpi::drawing::Rect tickBoxArea = getBounds();
	tickBoxArea.left = tickBoxArea.right - getHeight(tickBoxArea);

	// add label

	// default label style
	auto style = new primitive::TextBoxStyle(theme.labelText, gmpi::drawing::Colors::TransparentBlack);
	style->textAlignment = (int)gmpi::drawing::TextAlignment::Leading;

	canvas.add(style);

	// Draw the text
	auto tbox = new primitive::TextBox(style, lableArea, text.getSource() ? text.get() : "!!!");

	canvas.add(tbox);

	// Add the tickbox. (text)
	auto style3 = new primitive::TextBoxStyle(
		  theme.controlText
		, gmpi::drawing::Colors::TransparentBlack
	);
	style3->textAlignment = (int)gmpi::drawing::TextAlignment::Center;

	canvas.add(style3);

	// background rectangle
	{
		auto style2 = new primitive::ShapeStyle();
		style2->strokeColor = theme.separator; // an empty box shows on a page of its own colour
		style2->fillColor = theme.controlBackground;
		constexpr float radius = 4.f;

		canvas.add(style2);

		auto backGroundRect = new primitive::RoundedRectangle(style2, tickBoxArea, radius, radius);
		canvas.add(backGroundRect);
	}

	// Draw the tcheckk mark
	std::string checktext = value.get() ? "\xE2\x9C\x93" : " ";

	auto tickbox = new primitive::TextBox(style3, tickBoxArea, checktext);

	canvas.add(tickbox);

	// Clicking toggles the value
	auto clickDetector = new primitive::RectangleMouseTarget(tickBoxArea);
	{
		canvas.add(clickDetector);

		clickDetector->onPointerDown_callback = [this, clickDetector](const primitive::PointerEvent*)
			{
				if (validateAndSave)
					validateAndSave(!value.get());
				else
					value.request(!value.get());
			};

		// don't work?
		//clickDetector->onPointerUp_callback = [this, clickDetector](gmpi::drawing::Point)
		//	{
		//		value.set()(!value.get());
		//	};
	}
}
namespace
{
// Draws a TabBarView's titles and its selection bar, measuring each title as
// it goes and handing the rectangles back to the view for hit-testing.
struct TabStripVisual : public primitive::RectangularVisual
{
	const TabBarView& view;
	int32_t selected;
	int32_t hovered;

	TabStripVisual(const TabBarView& pview, int32_t pselected, int32_t phovered)
		: RectangularVisual(pview.getBounds()), view(pview), selected(pselected), hovered(phovered) {}

	void Draw(gmpi::drawing::Graphics& g) const override
	{
		const auto& theme = currentTheme();

		constexpr float barHeight = 3.f;
		const float textHeight = (getHeight(bounds) - barHeight - 4.f) * 0.75f;
		const std::array<std::string_view, 1> families{ "system-ui" };
		auto format = g.getFactory().createTextFormat(textHeight, families);
		format.setWordWrapping(gmpi::drawing::WordWrapping::NoWrap);

		auto muted = g.createSolidColorBrush(theme.labelText);
		auto hover = g.createSolidColorBrush(gmpi::drawing::interpolateColor(theme.labelText, theme.controlText, 0.5f));
		auto chosen = g.createSolidColorBrush(theme.controlText);
		auto accent = g.createSolidColorBrush(theme.accent);

		// The gap between titles is a fraction of the text size, so it scales
		// with it as the Pivot's does.
		const float gap = textHeight * 0.9f;
		view.titleRects.clear();
		float x = bounds.left;
		for (int32_t i = 0; i < (int32_t)view.titles.size(); ++i)
		{
			const auto& title = view.titles[i];
			const float w = format.getTextExtentU(title).width;
			const gmpi::drawing::Rect textRect{ x, bounds.top, x + w, bounds.bottom - barHeight - 4.f };

			auto& brush = (i == selected) ? chosen : (i == hovered ? hover : muted);
			g.drawTextU(title, format, textRect, brush, gmpi::drawing::DrawTextOptions::Clip);

			if (i == selected)
			{
				const gmpi::drawing::Rect bar{ x, bounds.bottom - barHeight, x + w, bounds.bottom };
				g.fillRoundedRectangle({ bar, barHeight * 0.5f, barHeight * 0.5f }, accent);
			}

			// The clickable area runs to the next title, so the gaps are not dead.
			view.titleRects.push_back({ x - gap * 0.5f, bounds.top, x + w + gap * 0.5f, bounds.bottom });
			x += w + gap;
		}
	}
};
} // namespace

TabBarView::TabBarView(std::vector<std::string> ptitles, gmpi::drawing::Rect pbounds)
	: bounds(pbounds), titles(std::move(ptitles))
{
	selected.addObserver([this]()
		{
			setDirty();
		});
}

int32_t TabBarView::titleAt(gmpi::drawing::Point p) const
{
	for (int32_t i = 0; i < (int32_t)titleRects.size(); ++i)
	{
		if (pointInRect(p, titleRects[i]))
			return i;
	}
	return -1;
}

void TabBarView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	canvas.add(new TabStripVisual(*this, selected.getSource() ? selected.get() : -1, hovered));

	auto clickDetector = new primitive::RectangleMouseTarget(getBounds());
	canvas.add(clickDetector);

	clickDetector->onHover_callback = [this](bool over)
		{
			if (!over && (hovered != -1 || pressed != -1))
			{
				hovered = pressed = -1;
				setDirty();
			}
		};

	clickDetector->onPointerMove_callback = [this](gmpi::drawing::Point p)
		{
			const auto i = titleAt(p);
			if (i != hovered)
			{
				hovered = i;
				setDirty();
			}
		};

	clickDetector->onPointerDown_callback = [this](const primitive::PointerEvent* e)
		{
			pressed = titleAt(e->position);
		};

	clickDetector->onPointerUp_callback = [this](gmpi::drawing::Point p)
		{
			// As a button: the release must land on the title that was pressed.
			const auto i = titleAt(p);
			const bool clicked = i >= 0 && i == pressed;
			pressed = -1;
			if (!clicked || (selected.getSource() && i == selected.get()))
				return;

			// LAST, as ButtonView: the handler may rebuild the form this strip
			// lives on.
			if (validateAndSave)
				validateAndSave(i);
			else if (auto* source = selected.getSource())
				source->set(i);
		};
}

ButtonView::ButtonView(gmpi::drawing::Rect pbounds) : bounds(pbounds)
{
	text.addObserver([this]()
		{
			setDirty();
		});
}

ButtonView::ButtonView(std::string_view caption, gmpi::drawing::Rect pbounds) : ButtonView(pbounds)
{
	// Manage the caption's state myself, the way TextLabelView's builder does,
	// so the common case - a button whose text never changes - needs no State
	// object at the call site. Binding text.setSource() to one afterwards still
	// works and takes over.
	auto state = std::make_unique<gmpi_forms::State<std::string>>();
	state->set(std::string(caption));
	text.setSource(state.get());
	selfOwnedStates.push_back(std::move(state));
}

void ButtonView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	renderButton(env, canvas, [this](gmpi::drawing::Rect)
		{
			if (onClick)
				onClick();
		});
}

void ButtonView::drawCaption(primitive::Canvas& canvas, gmpi::drawing::Color color) const
{
	auto textStyle = new primitive::TextBoxStyle(
		color
		, gmpi::drawing::Colors::TransparentBlack
	);
	textStyle->textAlignment = (int)gmpi::drawing::TextAlignment::Center;
	textStyle->paragraphAlignment = (int)gmpi::drawing::ParagraphAlignment::Center;
	canvas.add(textStyle);

	canvas.add(new primitive::TextBox(textStyle, getBounds(), text.get()));
}

void ButtonView::renderButton(gmpi_forms::Environment* env, primitive::Canvas& canvas, std::function<void(gmpi::drawing::Rect absoluteBounds)> released) const
{
	const auto& theme = currentTheme();

	// Hover and press blend the control background TOWARDS the text colour
	// rather than lightening it. A fixed lightening reads as "brighter" in the
	// dark theme and as "washed out" in the light one; blending toward the
	// colour that is guaranteed to contrast with it is the same gesture in
	// both, with no second set of theme tokens to keep in step.
	const float lift = !enabled ? 0.0f : (pressed ? 0.28f : (hovered ? 0.12f : 0.0f));
	const auto textColor = accent ? theme.accentText : theme.controlText;
	const auto faceColor = gmpi::drawing::interpolateColor(accent ? theme.accent : theme.controlBackground, textColor, lift);

	primitive::RoundedRectangle* face{};
	{
		auto shapeStyle = new primitive::ShapeStyle();

		// OUTLINED, unlike the combo boxes and text fields around it, which
		// leave strokeColor transparent. controlBackground sits 12/255 from
		// panelBackground in the dark theme - deliberately subtle, and enough
		// for a control whose affordance is a chevron or a caret, but a button
		// has neither. Without the outline it is invisible until hovered, which
		// is precisely when a button no longer needs to advertise itself.
		shapeStyle->strokeColor = accent ? gmpi::drawing::Colors::TransparentBlack : theme.separator;
		shapeStyle->fillColor = faceColor;
		canvas.add(shapeStyle);

		constexpr float radius = 4.f;
		face = new primitive::RoundedRectangle(shapeStyle, getBounds(), radius, radius);
		canvas.add(face);
	}

	// greyed: its caption most of the way to its face.
	drawCaption(canvas, enabled ? textColor : gmpi::drawing::interpolateColor(faceColor, textColor, 0.35f));

	auto clickDetector = new primitive::RectangleMouseTarget(getBounds());
	clickDetector->toolTip = toolTip;
	canvas.add(clickDetector);

	if (!enabled)
		return;

	clickDetector->onHover_callback = [this](bool over)
		{
			// Leaving un-pushes. A press abandoned by dragging away never
			// reaches onPointerUp - the hit test refuses it - so without this
			// the button stays drawn pushed in until something else repaints.
			const bool wasPressed = pressed;
			if (hovered == over && !(wasPressed && !over))
				return;

			hovered = over;
			if (!over)
				pressed = false;

			setDirty();
		};

	clickDetector->onPointerDown_callback = [this](const primitive::PointerEvent*)
		{
			pressed = true;
			setDirty();
		};

	clickDetector->onPointerUp_callback = [this, face, released = std::move(released)](gmpi::drawing::Point)
		{
			// Only a release that follows a press ON this button counts; one
			// that began elsewhere and happened to end here does not.
			if (!pressed)
				return;

			pressed = false;
			setDirty();

			// LAST. setDirty only marks - the rebuild that destroys this
			// callback happens at the next paint - but the handler may close
			// the page this button lives on, so nothing may touch the view
			// after it runs.
			released(transformRect(face->parent->getTransform(), bounds)); // as scrolled
		};
}

void MenuButtonView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	renderButton(env, canvas, [this, env](gmpi::drawing::Rect absoluteBounds)
		{
			gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
			env->dialogHost->createPopupMenu(&absoluteBounds, unknown.put());
			menu = unknown.as<gmpi::api::IPopupMenu>();

			if (!menu)
				return;

			menu->setAlignment((int32_t)gmpi::drawing::TextAlignment::Leading);

			// it answers when it closes, perhaps after a rebuild: it gets what outlives this button, and the list it shows.
			gmpi::shared_ptr<gmpi::api::IUnknown> callback;
			callback.attach(new gmpi::sdk::PopupMenuCallback(
				[env, shownMenu = menu.get(), shown = enum_list.get(), commit = enum_value.requestLater()](int32_t selectedIndex)
				{
					env->popupInUse = shownMenu; // the choice may rebuild the view: the list outlasts its callback. Not owned here, which would be a cycle.

					if (commit)
						commit(enumListLookupIndex(shown, selectedIndex).id);
				}
			));

			const auto chosen = enum_value.get();
			for (auto& [index, id, text] : parseEnumList(enum_list.get()))
			{
				const auto flags = id == chosen ? static_cast<int32_t>(gmpi::api::PopupMenuFlags::Ticked) : 0;
				menu->addItem(text.c_str(), index, flags, callback.get());
			}

			menu->showAsync();
		});
}

ProgressBarView::ProgressBarView(gmpi::drawing::Rect pbounds) : bounds(pbounds)
{
	fraction.addObserver([this]()
		{
			setDirty();
		});
}

void ProgressBarView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();
	const auto r = getBounds();
	const float radius = 0.5f * (r.bottom - r.top);

	auto track = new primitive::ShapeStyle();
	track->strokeColor = gmpi::drawing::Colors::TransparentBlack;
	track->fillColor = theme.controlBackground;
	canvas.add(track);
	canvas.add(new primitive::RoundedRectangle(track, r, radius, radius));

	const float f = std::clamp(fraction.get(), 0.0f, 1.0f);
	if (f <= 0.0f)
		return;

	auto fill = new primitive::ShapeStyle();
	fill->strokeColor = gmpi::drawing::Colors::TransparentBlack;
	fill->fillColor = theme.accent;
	canvas.add(fill);
	auto bar = r;
	bar.right = bar.left + std::max(2 * radius, f * (r.right - r.left));
	canvas.add(new primitive::RoundedRectangle(fill, bar, radius, radius));
}

void FileBrowseButtonView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();
	// Add a text box.
	const float itemHeight = 13;
	gmpi::drawing::Rect textBoxArea = getBounds();
	textBoxArea.bottom = textBoxArea.top + itemHeight;

	// default text style
	auto style = new primitive::TextBoxStyle(
		theme.controlText
		, gmpi::drawing::Colors::TransparentBlack
	);
	style->textAlignment = (int)gmpi::drawing::TextAlignment::Center;
	canvas.add(style);

	// background rectangle
	{
		auto style2 = new primitive::ShapeStyle();
		style2->strokeColor = gmpi::drawing::Colors::TransparentBlack;
		style2->fillColor = theme.controlBackground;
		constexpr float radius = 4.f;

		canvas.add(style2);

		auto backGroundRect = new primitive::RoundedRectangle(style2, getBounds(), radius, radius);
		canvas.add(backGroundRect);
	}

	// Draw the text on the button
	canvas.add(
		new primitive::TextBox(style, getBounds(), "\xE2\x80\xA6") // unicode ellipsis '…'
	);

	// Clicking over the textLabel brings up a native combo box
	auto clickDetector = new primitive::RectangleMouseTarget(textBoxArea);
	{
		canvas.add(clickDetector);

		const auto textRect = clickDetector->bounds;

		clickDetector->onPointerDown_callback = [this, clickDetector, env](const primitive::PointerEvent*)
			{
				// creat file-browser
				const auto dialogType = saveMode ? gmpi::api::FileDialogType::Save : gmpi::api::FileDialogType::Open;

				gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
				env->dialogHost->createFileDialog((int32_t)dialogType, unknown.put());
				fileDialog = unknown.as<gmpi::api::IFileDialog>();

				if (!fileDialog)
					return;

				const std::filesystem::path filename = value.get();

				fileDialog->setInitialFilename(filename.filename().string().c_str());
				const auto folder = filename.has_parent_path() ? filename.parent_path().string() : initialDirectory;
				if (!folder.empty())
					fileDialog->setInitialDirectory(folder.c_str());

				for (const auto& [ext, desc] : extensions)
					fileDialog->addExtension(ext.c_str(), desc.c_str());
				if (extensions.empty() && filename.has_extension())
					fileDialog->addExtension(filename.extension().string().substr(1).c_str()); // without the dot
				fileDialog->addExtension("*");

				// it answers when it closes, perhaps after a rebuild: it gets what outlives this button.
				std::function<void(const std::string&)> commit = validateAndSave;
				if (!commit)
					commit = value.requestLater();

				fileDialog->showAsync(
					nullptr,
					new gmpi::sdk::FileDialogCallback(
						[commit = std::move(commit)](const std::string& selectedPath) -> void
						{
							if (commit)
								commit(selectedPath);
						})
				);
			};
	}
}

void ColorSwatchView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();

	// inset a touch, so it doesn't touch its neighbours
	auto swatch = getBounds();
	swatch.left += 2.f;
	swatch.top += 2.f;
	swatch.right -= 2.f;
	swatch.bottom -= 2.f;

	auto style = new primitive::ShapeStyle();
	style->fillColor = mixed ? theme.controlBackground : value.get();
	style->strokeColor = theme.separator; // keeps a light or transparent colour visible
	canvas.add(style);
	canvas.add(new primitive::Rectangle(style, swatch));

	if (mixed)
	{
		auto textStyle = new primitive::TextBoxStyle(theme.controlText, gmpi::drawing::Colors::TransparentBlack);
		textStyle->textAlignment = (int)gmpi::drawing::TextAlignment::Center;
		canvas.add(textStyle);

		// larger than the swatch: Mac CoreText can fail to render in a small text box (see TickBox).
		auto textArea = getBounds();
		textArea.left -= 6.f;
		textArea.right += 6.f;
		textArea.bottom += 8.f;
		canvas.add(new primitive::TextBox(textStyle, textArea, "\xE2\x80\x93")); // en dash
	}

	if (readOnly)
		return;

	auto clickDetector = new primitive::RectangleMouseTarget(getBounds());
	canvas.add(clickDetector);

	clickDetector->onPointerDown_callback = [this, env](const primitive::PointerEvent*)
		{
			if (!env || !env->dialogHost)
				return;

			gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
			env->dialogHost->createColorDialog(mixed ? gmpi::drawing::Colors::Black : value.get(), unknown.put());
			colorDialog = unknown.as<gmpi::api::IColorDialog>();
			if (!colorDialog)
				return; // no picker on this platform

			// it answers when it closes, perhaps after a rebuild: it gets what outlives this swatch.
			std::function<void(gmpi::drawing::Color)> commit = validateAndSave;
			if (!commit)
				commit = value.requestLater();

			colorDialog->showAsync(new gmpi::sdk::ColorDialogCallback(
				[commit = std::move(commit)](gmpi::drawing::Color picked)
				{
					if (commit)
						commit(picked);
				}));
		};
}

void PopupMenuView::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	const auto& theme = currentTheme();
	gmpi::drawing::Rect textBoxArea = getBounds();

	// default text style
	auto style = new primitive::TextBoxStyle(theme.labelText, gmpi::drawing::Colors::TransparentBlack);
	style->bodyHeight = getHeight(textBoxArea) * 0.8f;
	style->textAlignment = (int)gmpi::drawing::TextAlignment::Leading;
	canvas.add(style);

	// Draw the text
	auto tbox = new primitive::TextBox(style, textBoxArea, text2.get());
	canvas.add(tbox);

	// Clicking the label brings up a popup menu
	auto clickDetector = new primitive::RectangleMouseTarget(textBoxArea);
	canvas.add(clickDetector);

	clickDetector->onPointerDown_callback = [this, tbox, env](const primitive::PointerEvent*)
		{
			// account for scrolling
			const auto absoluteBounds = transformRect(tbox->parent->getTransform(), bounds);

			// create popup menu
			gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
			env->dialogHost->createPopupMenu(&absoluteBounds, unknown.put());
			popupMenu = unknown.as<gmpi::api::IPopupMenu>();

			if (!popupMenu)
				return;

			popupMenu->setAlignment((int32_t)gmpi::drawing::TextAlignment::Leading);

			// Single per-item callback shared across all items: only the chosen item's callback fires.
			gmpi::shared_ptr<gmpi::api::IUnknown> callback;
			callback.attach(new gmpi::sdk::PopupMenuCallback(
				[this](int32_t selectedId)
				{
					if (onItemSelected && selectedId > 0)
					{
						onItemSelected(selectedId);
					}
				}
			));

			constexpr int32_t flags{};
			for (auto& [index, id, text] : parseEnumList(menuItems.get()))
			{
				popupMenu->addItem(text.c_str(), id, flags, callback.get());
			}

			popupMenu->showAsync();
		};
}

ScrollPortal::ScrollInfo ScrollPortal::calcScrollBar() const
{
	const auto visibleLength = getHeight(bounds);
	const auto contentLength = std::max(visibleLength, (getHeight(portal->getContentRect())));
	const auto thumbLength = (visibleLength / contentLength) * visibleLength;
	const auto thumbPosition = (-scroll_state.get() / std::max(contentLength - visibleLength, 0.01f)) * (visibleLength - thumbLength);

	return { visibleLength, contentLength, thumbLength, thumbPosition };
}

void ScrollPortal::Render(gmpi_forms::Environment* env, primitive::Canvas& canvas) const
{
	auto scrollBarBounds = bounds;
	scrollBarBounds.left = scrollBarBounds.right - 12;

	auto contentBounds = bounds;
	contentBounds.right = scrollBarBounds.left;

	portal = new primitive::Portal(contentBounds);
	canvas.add(portal);

	mouseportal = new primitive::MousePortal(contentBounds);
	canvas.add(mouseportal);

	// testing scrolling from mouse-wheel.
	auto mt = new primitive::RectangleMouseTarget(contentBounds);
	canvas.add(mt);

	// Scroll-bar
	{
		const auto& theme = currentTheme();
		// drawing

		// background
		auto scrollBarBackgroundStyle = new primitive::ShapeStyle();
		scrollBarBackgroundStyle->strokeColor = gmpi::drawing::Colors::TransparentBlack;
		scrollBarBackgroundStyle->fillColor = theme.scrollbarTrack;
		canvas.add(new primitive::Rectangle(scrollBarBackgroundStyle, scrollBarBounds));
		canvas.add(scrollBarBackgroundStyle);

		//thumb
		auto scrollBarStyle = new primitive::ShapeStyle();
		scrollBarStyle->strokeColor = gmpi::drawing::Colors::TransparentBlack;
		scrollBarStyle->fillColor = theme.scrollbarThumb;
		auto r = scrollBarBounds;
		r.left += 4;
		r.right -= 4;
		scrollThumb = new primitive::RoundedRectangle(scrollBarStyle, r, 4.0f, 4.0f);
		canvas.add(scrollThumb);
		canvas.add(scrollBarStyle);

		// mouse
		scrollThumbMouseTarget = new primitive::RectangleMouseTarget(scrollBarBounds);
		canvas.add(scrollThumbMouseTarget);

		scrollThumbMouseTarget->onPointerDown_callback = [this](const primitive::PointerEvent* e)
			{
				// capture the scroller *state*, and manipulate it directly. let updates flow only from the state forward.
				e->boss->captureMouse(
					[this](gmpi::drawing::Size delta)
					{
						const auto info = calcScrollBar();
						const float scrollRatio = (std::max)(0.0f, info.contentLength) / (std::max)(1.0f, info.visibleLength);

						gmpi_forms::StateRef<float> scroll(scroll_state);

						const auto newScroll = std::clamp(scroll.get() - scrollRatio * delta.height, -(info.contentLength - info.visibleLength), 0.0f);

						// the scrollbar owns/drives this state: write the source State directly (StateRef is read-only).
						scroll.getSource()->set(newScroll);
					}
				);
			};
	}

	// the portal is an observer of the scroll state, so that it can update its transform when the scroll changes.
	scroll_state.addObserver([this, contentBounds]()
		{
			portal->setScroll(0, scroll_state.get());
			mouseportal->setScroll(0, scroll_state.get());

			// draw the scroll thumb
			const auto visibleLength = getHeight(contentBounds);
			const auto contentLength = std::max(visibleLength, (getHeight(portal->getContentRect())));
			const auto thumbLength = (visibleLength / contentLength) * visibleLength;
			const auto thumbPosition = (-scroll_state.get() / std::max(contentLength - visibleLength, 0.01f)) * (visibleLength - thumbLength);

			auto scrollThumbBounds = scrollThumb->bounds;
			scrollThumbBounds.top = contentBounds.top + thumbPosition;
			scrollThumbBounds.bottom = scrollThumbBounds.top + thumbLength;
			scrollThumb->setBounds(scrollThumbBounds);
			scrollThumbMouseTarget->bounds = scrollThumbBounds;

		});

	// create a persistent state to store the current vertical scroll position
	// (per-instance suffix lets multiple ScrollPortals in one form keep independent state)
	env->reg(scroll_state, name.empty() ? std::string("ScrollPortal.scroll") : "ScrollPortal.scroll." + name);

	// the mouse target updates the model, not the portal directly.
	mt->onMouseWheel_callback = [this, contentBounds](int32_t flags, int32_t delta, gmpi::drawing::Point p)
		{
			const auto maxScroll = -(std::max)(0.0f, portal->getContentRect().bottom - contentBounds.bottom);
			const auto newScroll = std::clamp(scroll_state.get() + delta * 0.2f, maxScroll, 0.0f);

			// the scrollbar owns/drives this state: write the source State directly (StateRef is read-only).
			scroll_state.getSource()->set(newScroll);
		};
}

bool ScrollPortal::RenderIfDirty(
	gmpi_forms::Environment* env,
	primitive::IVisualParent& parent_visual,
	primitive::IMouseParent& mouseParent
) const
{
	// Fast out: nothing below us needs attention.
	if (!dirty && !childDirty)
		return false;

	// render myself
	const auto iwasdirty = dirty;
	bool contentChanged = dirty; // a full self-rebuild always replaces the portal, so content is "new"

	if (dirty)
	{
		// Rebuild self — this creates a fresh, empty Portal/MousePortal.
		View::RenderIfDirty(env, parent_visual, mouseParent);

		// The new portal is empty; we must render children into it now,
		// otherwise the next frame's fast-out will skip them and they'll never appear.
		// (Children keep their own dirty flag, so this just forces their first render into the new portal.)
		for (auto& view : childViews)
			view->RenderIfDirty(env, *portal, *mouseportal);
	}
	else
	{
		// selectivly update children that are dirty.
		gmpi::forms::primitive::Interactor* mouseState{};

		if (mouseportal)
			mouseState = mouseportal->saveMouseState(); // was discarded, so restore below always cleared the hover

		bool childWasDirty = false;
		for (auto& view : childViews)
			childWasDirty |= view->RenderIfDirty(env, *portal, *mouseportal);

		if (childWasDirty && mouseportal)
			mouseportal->restoreMouseState(mouseState);

		if (childWasDirty)
		{
			// Children swapped their visuals in/out of the portal, so its cached
			// contentBounds is stale — drop it so getContentRect() recomputes.
			portal->contentBounds = {};
			contentChanged = true;
		}
	}

	childDirty = false;

	if (contentChanged)
		scroll_state.onChanged(); // content size may have changed — refresh thumb length/position

	return iwasdirty;
}

void ScrollPortal::doLayout()
{
	doChildLayout();
}

void View::setDirty() const
{
	dirty = true;

	// Bubble "something below me is dirty" up to the root (Form).
	// Stop once we hit an ancestor that's already marked — no point continuing.
	for (ViewParent* p = parent; p && !p->childDirty; )
	{
		p->childDirty = true;
		p = p->asView ? p->asView->parent : nullptr;
	}
}
void View::clear2()
{
	visuals.clear();
	mouseTargets.clear();

	children.visuals.clear();
	children.mouseTargets.clear();
	children.styles.clear();
}

void View::OnModelWillChange()
{
	setDirty();
}

bool View::RenderIfDirty(
	gmpi_forms::Environment* env,
	primitive::IVisualParent& parent_visual,
	primitive::IMouseParent& mouseParent
) const
{
	if (!dirty)
		return false;

	dirty = false;

	// insert at current position in display-list if available, else at the end.
	auto prevVisual = visuals.first ? visuals.first->peerPrev : parent_visual.getDisplayList().lastVisual.peerPrev;
	auto prevMouseTarget = mouseTargets.first ? mouseTargets.first->peerPrev : mouseParent.getMouseTargetList().lastMouseTarget.peerPrev;

	// invalidate old visuals
	for(auto& c : children.visuals)
	{
		c->parent = &parent_visual;
		parent_visual.Invalidate(c->ClipRect());
	}

	// remove old render and mouse-targets from linked-lists
	visuals.unlink();
	mouseTargets.unlink();

	// free objects
	children.clear();

	Render(env, children);

	visuals.replace(prevVisual, children.visuals);
	mouseTargets.replace(prevMouseTarget, children.mouseTargets);

	// invalidate new visuals
	for (auto& c : children.visuals)
	{
		c->parent = &parent_visual;
		parent_visual.Invalidate(c->ClipRect());
	}

	for (auto& c : children.mouseTargets)
		c->mouseParent = &mouseParent;

	return true;
}
} // namespace gmpi::ui::builder
