#include <gtest/gtest.h>
#include <string>
#include <filesystem>
#include <cstdlib>
#include <cstdio>

#include "experimental/forms.h"

namespace UnitTestGmpiForms
{

class TestUI : public ::testing::Test
{
};

TEST_F(TestUI, GridVerticalStacks)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;
	{
		gmpi::ui::builder::Grid::Initializer spec;
		spec.gap = 10.0f;

		gmpi::drawing::Rect bounds{ 0.0f, 0.0f, 100.0f, 100.0f };

		gmpi::ui::Grid grid(spec, bounds);
			gmpi::ui::Label first("First");
			gmpi::ui::Label second("Second");
	}

	builder.doChildLayout();

	ASSERT_EQ(1u, builder.childViews.size()); // one child, the grid.
	auto gridView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	ASSERT_NE(gridView, nullptr);
	auto& views = gridView->childViews;

	const auto b0 = views[0]->getBounds();
	const auto b1 = views[1]->getBounds();

	// rowHeight = (100 - 10) / 2 = 45
	EXPECT_FLOAT_EQ(0.0f, b0.top);
	EXPECT_FLOAT_EQ(45.0f, b0.bottom);

	EXPECT_FLOAT_EQ(55.0f, b1.top);
	EXPECT_FLOAT_EQ(100.0f, b1.bottom);
}

TEST_F(TestUI, GridAutoRowsUsesFixedHeightAndResizesBottomToFitChildren)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	gmpi::ui::builder::Grid::Initializer spec;
	spec.gap = 5.0f;
	spec.auto_rows = 20.0f;

	gmpi::drawing::Rect bounds{ 0.0f, 10.0f, 200.0f, 999.0f };

	gmpi::ui::Grid grid(spec, bounds);
		gmpi::ui::Label one("One");
		gmpi::ui::Label two("Two");
		gmpi::ui::Label three("Three");

	builder.doChildLayout();

	ASSERT_EQ(1u, builder.childViews.size()); // one child, the grid.
	auto gridView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	ASSERT_NE(gridView, nullptr);
	auto& views = gridView->childViews;

	ASSERT_EQ(3u, views.size());

	// 3 rows * 20 + 2 gaps * 5 = 70 total height, starting at top=10 -> bottom=80.
	EXPECT_FLOAT_EQ(80.0f, gridView->bounds.bottom);

	const auto b0 = views[0]->getBounds();
	const auto b1 = views[1]->getBounds();
	const auto b2 = views[2]->getBounds();

	EXPECT_FLOAT_EQ(10.0f, b0.top);
	EXPECT_FLOAT_EQ(30.0f, b0.bottom);

	EXPECT_FLOAT_EQ(35.0f, b1.top);
	EXPECT_FLOAT_EQ(55.0f, b1.bottom);

	EXPECT_FLOAT_EQ(60.0f, b2.top);
	EXPECT_FLOAT_EQ(80.0f, b2.bottom);
}

// test grid automatically sizing children (and stacking vertically)
TEST_F(TestUI, GridAutoSizeVertical)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	gmpi::ui::builder::Grid::Initializer spec;
	spec.gap = 3.0f;
	spec.auto_rows = 20.0f;
	spec.auto_columns = 30.0f;

	gmpi::drawing::Rect bounds{ 0.0f, 10.0f, 10.0f, 0.0f };

	gmpi::ui::Grid grid(spec, bounds);
		gmpi::ui::Label one("One");
		gmpi::ui::Label two("Two");

	builder.doChildLayout();

	ASSERT_EQ(1u, builder.childViews.size()); // one child, the grid.
	auto gridView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	ASSERT_NE(gridView, nullptr);
	auto& views = gridView->childViews;

	ASSERT_EQ(2u, views.size());

	const auto b0 = views[0]->getBounds();
	const auto b1 = views[1]->getBounds();

	EXPECT_FLOAT_EQ(30.0f, getWidth(b0));
	EXPECT_FLOAT_EQ(20.0f, getHeight(b0));

	EXPECT_FLOAT_EQ(b0.bottom + spec.gap, b1.top);
	EXPECT_FLOAT_EQ(30.0f, getWidth(b1));
	EXPECT_FLOAT_EQ(20.0f, getHeight(b1));
}

// test grid automatically sizing children (and stacking horizontally)
TEST_F(TestUI, GridAutoSizeHorizontal)
{
	// create a blank form.
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	// create a grid
	gmpi::ui::builder::Grid::Initializer spec;
	spec.gap = 3.0f;
	spec.auto_rows = 20.0f;
	spec.auto_columns = 30.0f;
	spec.auto_flow = gmpi::ui::builder::Grid::eAutoFlow::columns;

	gmpi::drawing::Rect bounds{ 0.0f, 10.0f, 10.0f, 0.0f };

	gmpi::ui::Grid grid(spec, bounds);
		gmpi::ui::Label one("One");
		gmpi::ui::Label two("Two");

	// layout grid and children.
	builder.doChildLayout();


	ASSERT_EQ(1u, builder.childViews.size()); // one child, the grid.
	auto gridView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	ASSERT_NE(gridView, nullptr);
	auto& views = gridView->childViews;

	ASSERT_EQ(2u, views.size());

	const auto b0 = views[0]->getBounds();
	const auto b1 = views[1]->getBounds();

	EXPECT_FLOAT_EQ(30.0f, getWidth(b0));
	EXPECT_FLOAT_EQ(20.0f, getHeight(b0));

	EXPECT_FLOAT_EQ(b0.right + spec.gap, b1.left);
	EXPECT_FLOAT_EQ(30.0f, getWidth(b1));
	EXPECT_FLOAT_EQ(20.0f, getHeight(b1));
}

// tests that a grid inside a grid works as per CSS.
// the inner grid is larger than the outer, but the outer should ignore that.
TEST_F(TestUI, NestedGrids)
{
	// create a blank form.
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	// create a grid
	gmpi::ui::builder::Grid::Initializer spec;
	spec.gap = 3.0f;
	spec.auto_rows = 20.0f;
	spec.auto_columns = 30.0f;
	spec.auto_flow = gmpi::ui::builder::Grid::eAutoFlow::rows;

	constexpr float innerGap = 1.0f;

	gmpi::drawing::Rect bounds{ 0.0f, 10.0f, 10.0f, 0.0f };

	{
		gmpi::ui::Grid grid(spec, bounds);
		{
			gmpi::ui::Grid inner_grid({ .gap = innerGap, .auto_rows = 13.f, .auto_columns = 50.0f, .auto_flow = gmpi::ui::builder::ViewParent::eAutoFlow::columns });
			{
				gmpi::ui::Label label1("top-left");
				gmpi::ui::Label label2("top-right");
			}
		}
	}

	// layout grid and children.
	builder.doChildLayout();


	ASSERT_EQ(1u, builder.childViews.size()); // one child, the grid.
	auto gridView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	ASSERT_NE(gridView, nullptr);
	auto& views = gridView->childViews;

	ASSERT_EQ(1u, views.size());
	auto innerGridView = dynamic_cast<gmpi::ui::builder::Grid*>(views[0].get());
	auto& innerViews = innerGridView->childViews;
	ASSERT_EQ(2u, innerViews.size()); // one child, the grid.

	const auto b0 = views[0]->getBounds();
	const auto b1 = innerViews[0]->getBounds();
	const auto b2 = innerViews[1]->getBounds();

	// outer grid
	EXPECT_FLOAT_EQ(30.0f, getWidth(b0));
	EXPECT_FLOAT_EQ(20.0f, getHeight(b0));

	// inner items size by inner spec (50 x 13)
	EXPECT_FLOAT_EQ(50.0f, getWidth(b1));
	EXPECT_FLOAT_EQ(13.0f, getHeight(b1));

	// inner items stacked by inner spec (gap 1)
	EXPECT_FLOAT_EQ(b0.left, b1.left);
	EXPECT_FLOAT_EQ(b1.right + innerGap, b2.left);
}

// View::getDesired{Width,Height}() default reads bounds — leaf views can encode
// their intrinsic size in the constructor's bounds rect.
TEST_F(TestUI, ViewDesiredSizeDefaultsToBoundsDimensions)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	gmpi::ui::Label label("test", { 0.f, 5.f, 50.f, 23.f });

	EXPECT_FLOAT_EQ(50.0f, label.view->getDesiredWidth());
	EXPECT_FLOAT_EQ(18.0f, label.view->getDesiredHeight());
}

// auto_size() entries in column_heights resolve to each child's getDesiredHeight().
TEST_F(TestUI, GridColumnHeightsAutoSizeReadsChildBounds)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	{
		gmpi::ui::builder::Grid::Initializer spec;
		spec.gap = 5.0f;
		spec.column_heights = {
			gmpi::ui::builder::auto_size(),
			gmpi::ui::builder::auto_size(),
		};

		gmpi::drawing::Rect bounds{ 0.0f, 0.0f, 100.0f, 999.0f };

		gmpi::ui::Grid grid(spec, bounds);
			gmpi::ui::Label first("First",   { 0.f, 0.f, 0.f, 20.f });
			gmpi::ui::Label second("Second", { 0.f, 0.f, 0.f, 30.f });
	}

	builder.doChildLayout();

	auto gridView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	auto& views = gridView->childViews;

	const auto b0 = views[0]->getBounds();
	const auto b1 = views[1]->getBounds();

	// first row sized to first child's desired height (20)
	EXPECT_FLOAT_EQ(0.0f, b0.top);
	EXPECT_FLOAT_EQ(20.0f, b0.bottom);

	// gap 5, then second row sized to second child's desired height (30)
	EXPECT_FLOAT_EQ(25.0f, b1.top);
	EXPECT_FLOAT_EQ(55.0f, b1.bottom);
}

// default_track_size = auto_size() makes every unspecified track ask its child.
// Lets a Grid host an arbitrary number of content-sized rows without enumerating
// column_heights upfront.
TEST_F(TestUI, GridDefaultTrackSizeAutoSize)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	{
		gmpi::ui::builder::Grid::Initializer spec;
		spec.gap = 5.0f;
		spec.default_track_size = gmpi::ui::builder::auto_size();

		gmpi::drawing::Rect bounds{ 0.0f, 0.0f, 100.0f, 999.0f };

		gmpi::ui::Grid grid(spec, bounds);
			gmpi::ui::Label one("One",     { 0.f, 0.f, 0.f, 10.f });
			gmpi::ui::Label two("Two",     { 0.f, 0.f, 0.f, 15.f });
			gmpi::ui::Label three("Three", { 0.f, 0.f, 0.f, 20.f });
	}

	builder.doChildLayout();

	auto gridView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	auto& views = gridView->childViews;

	EXPECT_FLOAT_EQ(0.0f,  views[0]->getBounds().top);
	EXPECT_FLOAT_EQ(10.0f, views[0]->getBounds().bottom);

	EXPECT_FLOAT_EQ(15.0f, views[1]->getBounds().top);
	EXPECT_FLOAT_EQ(30.0f, views[1]->getBounds().bottom);

	EXPECT_FLOAT_EQ(35.0f, views[2]->getBounds().top);
	EXPECT_FLOAT_EQ(55.0f, views[2]->getBounds().bottom);
}

// When auto_size() points at a nested column-flow Grid, the outer reads
// the inner's getDesiredHeight() — which for column-flow returns the
// configured auto_rows (cross-axis) regardless of bounds height.
TEST_F(TestUI, GridAutoSizeReadsInnerColumnFlowGrid)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	{
		gmpi::ui::builder::Grid::Initializer outerSpec;
		outerSpec.gap = 3.0f;
		outerSpec.default_track_size = gmpi::ui::builder::auto_size();

		gmpi::drawing::Rect outerBounds{ 0.0f, 0.0f, 200.0f, 999.0f };
		gmpi::ui::Grid outer(outerSpec, outerBounds);

		auto makeRow = []() {
			gmpi::ui::builder::Grid::Initializer rowSpec;
			rowSpec.gap = 2.0f;
			rowSpec.auto_rows = 25.0f;
			rowSpec.auto_flow = gmpi::ui::builder::ViewParent::eAutoFlow::columns;
			rowSpec.column_widths = { gmpi::ui::builder::fr(1.0f), gmpi::ui::builder::fr(1.0f) };
			return rowSpec;
		};

		{
			gmpi::ui::Grid row1(makeRow());
				gmpi::ui::Label l1("a");
				gmpi::ui::Label l2("b");
		}
		{
			gmpi::ui::Grid row2(makeRow());
				gmpi::ui::Label l3("c");
				gmpi::ui::Label l4("d");
		}
	}

	builder.doChildLayout();

	auto outerView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	auto& outerKids = outerView->childViews;

	// each inner (column-flow) Grid reports auto_rows (25) as its desired height
	EXPECT_FLOAT_EQ(0.0f,  outerKids[0]->getBounds().top);
	EXPECT_FLOAT_EQ(25.0f, outerKids[0]->getBounds().bottom);

	// gap of 3 between rows
	EXPECT_FLOAT_EQ(28.0f, outerKids[1]->getBounds().top);
	EXPECT_FLOAT_EQ(53.0f, outerKids[1]->getBounds().bottom);
}

// When auto_size() points at a nested row-flow Grid (e.g. a "toggle group" of
// N items), the outer reads inner's main-axis extent: count*auto_rows + gaps.
TEST_F(TestUI, GridAutoSizeReadsInnerRowFlowGrid)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	{
		gmpi::ui::builder::Grid::Initializer outerSpec;
		outerSpec.gap = 3.0f;
		outerSpec.default_track_size = gmpi::ui::builder::auto_size();

		gmpi::drawing::Rect outerBounds{ 0.0f, 0.0f, 200.0f, 999.0f };
		gmpi::ui::Grid outer(outerSpec, outerBounds);

		// vertical Grid: 3 children × 16 each, gap 2 → 48 + 4 = 52 total
		gmpi::ui::builder::Grid::Initializer innerSpec;
		innerSpec.gap = 2.0f;
		innerSpec.auto_rows = 16.0f;

		gmpi::ui::Grid toggleGroup(innerSpec);
			gmpi::ui::Label a("a");
			gmpi::ui::Label b("b");
			gmpi::ui::Label c("c");
	}

	builder.doChildLayout();

	auto outerView = dynamic_cast<gmpi::ui::builder::Grid*>(builder.childViews[0].get());
	auto& outerKids = outerView->childViews;

	EXPECT_FLOAT_EQ(0.0f,  outerKids[0]->getBounds().top);
	EXPECT_FLOAT_EQ(52.0f, outerKids[0]->getBounds().bottom);
}

// A ScrollPortal's content is laid out in its parent's coordinates, so only the scroll may move it.
TEST_F(TestUI, PortalAwayFromOriginMovesContentByScrollOnly)
{
	using namespace gmpi::forms::primitive;

	struct Root : IVisualParent, displayList
	{
		void Invalidate(gmpi::drawing::Rect) const override {}
		gmpi_forms::Environment* getEnvironment() override { return {}; }
		displayList& getDisplayList() override { return *this; }
		gmpi::drawing::Matrix3x2 getTransform() const override { return {}; }
	} root;

	const gmpi::drawing::Rect bounds{ 200.0f, 30.0f, 400.0f, 300.0f };

	Portal portal(bounds);
	portal.parent = &root;
	portal.setScroll(0.0f, -10.0f);
	const auto drawn = gmpi::drawing::transformPoint(portal.getTransform(), { 210.0f, 40.0f });
	EXPECT_FLOAT_EQ(210.0f, drawn.x);
	EXPECT_FLOAT_EQ(30.0f, drawn.y);

	MousePortal mousePortal(bounds);
	mousePortal.setScroll(0.0f, -10.0f);
	const auto hit = gmpi::drawing::transformPoint(mousePortal.reverseTransform, { 210.0f, 30.0f });
	EXPECT_FLOAT_EQ(210.0f, hit.x);
	EXPECT_FLOAT_EQ(40.0f, hit.y);
}

// A widget can show a value no model holds; a copy of its ref keeps that value alive.
TEST_F(TestUI, StateRefOwnsAValueNoModelHolds)
{
	gmpi_forms::StateRef<std::string> ref;
	ref.own("first");
	EXPECT_EQ("first", ref.get());

	const gmpi_forms::StateRef<std::string> copy(ref);
	ref.own("second");
	EXPECT_EQ("second", ref.get());
	EXPECT_EQ("first", copy.get());

	gmpi_forms::State<std::string> model("model");
	ref.setSource(&model);
	EXPECT_EQ("model", ref.get());
	ref.setSource(nullptr);
}

// A number entry passes on only text that is a number, and a different one from the value it shows.
TEST_F(TestUI, NumberEditCommitsOnlyAChangedNumber)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	std::vector<double> committed;
	gmpi::ui::NumberEdit editor(1.5, [&](double v) { committed.push_back(v); });
	EXPECT_EQ("1.5", editor.view->text.get());
	EXPECT_FALSE(editor.view->mixed);

	for (const char* ignored : { "abc", "12abc", "", "  ", "1.50", " 1.5 ", "inf", "nan" })
		editor.view->validateAndSave(ignored);
	EXPECT_TRUE(committed.empty());

	editor.view->validateAndSave(" 2.25 ");
	editor.view->validateAndSave("-1e3");
	EXPECT_EQ((std::vector<double>{ 2.25, -1000.0 }), committed);
}

TEST_F(TestUI, NumberEditShowsTheFewestDigitsThatReadBack)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	const auto shown = [](double v) { return gmpi::ui::NumberEdit(v, {}).view->text.get(); };

	EXPECT_EQ("0", shown(0.0));
	EXPECT_EQ("100", shown(100.0));
	EXPECT_EQ("0.001", shown(0.001));
	EXPECT_EQ("0.1", shown(0.1));
	EXPECT_EQ("1000000", shown(1000000.0));
	EXPECT_EQ(1.0 / 3.0, std::strtod(shown(1.0 / 3.0).c_str(), nullptr));
}

// With no single value to show, any number is a change.
TEST_F(TestUI, NumberEditWithNoValueCommitsAnyNumber)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	std::vector<double> committed;
	gmpi::ui::NumberEdit editor(std::nullopt, [&](double v) { committed.push_back(v); });
	EXPECT_TRUE(editor.view->mixed);

	editor.view->validateAndSave("abc");
	editor.view->validateAndSave("0");
	EXPECT_EQ((std::vector<double>{ 0.0 }), committed);
}

TEST_F(TestUI, IntegerEditCommitsOnlyAChangedWholeNumber)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	std::vector<int32_t> committed;
	gmpi::ui::IntegerEdit editor(4, [&](int32_t v) { committed.push_back(v); });
	EXPECT_EQ("4", editor.view->text.get());

	for (const char* ignored : { "abc", "", "4", " 4 ", "4.5", "4x", "99999999999" })
		editor.view->validateAndSave(ignored);
	EXPECT_TRUE(committed.empty());

	editor.view->validateAndSave("-7");
	editor.view->validateAndSave(" 2147483647 ");
	EXPECT_EQ((std::vector<int32_t>{ -7, 2147483647 }), committed);
}

// a colour picker that answers when told to.
struct FakeColorDialog : public gmpi::api::IColorDialog
{
	gmpi::shared_ptr<gmpi::api::IColorDialogCallback> callback;

	gmpi::ReturnCode showAsync(gmpi::api::IUnknown* pcallback) override
	{
		gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
		unknown = pcallback;
		callback = unknown.as<gmpi::api::IColorDialogCallback>();
		return gmpi::ReturnCode::Ok;
	}

	GMPI_QUERYINTERFACE_METHOD(gmpi::api::IColorDialog);
	GMPI_REFCOUNT_NO_DELETE
};

struct FakeTextEdit : public gmpi::api::ITextEdit
{
	gmpi::shared_ptr<gmpi::api::ITextEditCallback> callback;

	gmpi::ReturnCode setText(const char*) override { return gmpi::ReturnCode::Ok; }
	gmpi::ReturnCode setAlignment(int32_t) override { return gmpi::ReturnCode::Ok; }
	gmpi::ReturnCode setTextSize(float) override { return gmpi::ReturnCode::Ok; }
	gmpi::ReturnCode showAsync(gmpi::api::IUnknown* pcallback) override
	{
		gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
		unknown = pcallback;
		callback = unknown.as<gmpi::api::ITextEditCallback>();
		return gmpi::ReturnCode::Ok;
	}

	GMPI_QUERYINTERFACE_METHOD(gmpi::api::ITextEdit);
	GMPI_REFCOUNT_NO_DELETE
};

// records the items; a test picks one by calling its callback.
struct FakePopupMenu : public gmpi::api::IPopupMenu
{
	struct Item
	{
		std::string text;
		int32_t id{};
		gmpi::shared_ptr<gmpi::api::IPopupMenuCallback> callback;
	};
	std::vector<Item> items;

	gmpi::ReturnCode addItem(const char* text, int32_t id, int32_t, gmpi::api::IUnknown* pcallback) override
	{
		gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
		unknown = pcallback;
		items.push_back({ text, id, unknown.as<gmpi::api::IPopupMenuCallback>() });
		return gmpi::ReturnCode::Ok;
	}
	gmpi::ReturnCode setAlignment(int32_t) override { return gmpi::ReturnCode::Ok; }
	gmpi::ReturnCode showAsync() override { return gmpi::ReturnCode::Ok; }

	GMPI_QUERYINTERFACE_METHOD(gmpi::api::IPopupMenu);
	GMPI_REFCOUNT_NO_DELETE
};

// records what it is opened on; a test answers by calling the callback.
struct FakeFileDialog : public gmpi::api::IFileDialog
{
	std::string filename;
	std::string directory;
	gmpi::shared_ptr<gmpi::api::IFileDialogCallback> callback;

	gmpi::ReturnCode addExtension(const char*, const char*) override { return gmpi::ReturnCode::Ok; }
	gmpi::ReturnCode setInitialFilename(const char* text) override { filename = text; return gmpi::ReturnCode::Ok; }
	gmpi::ReturnCode setInitialDirectory(const char* text) override { directory = text; return gmpi::ReturnCode::Ok; }
	gmpi::ReturnCode showAsync(const gmpi::drawing::Rect*, gmpi::api::IUnknown* pcallback) override
	{
		gmpi::shared_ptr<gmpi::api::IUnknown> unknown;
		unknown = pcallback;
		callback = unknown.as<gmpi::api::IFileDialogCallback>();
		return gmpi::ReturnCode::Ok;
	}

	GMPI_QUERYINTERFACE_METHOD(gmpi::api::IFileDialog);
	GMPI_REFCOUNT_NO_DELETE
};

// offers a colour picker, a text editor, a menu and a file dialog.
struct FakeDialogHost : public gmpi::api::IDialogHost
{
	FakeColorDialog dialog;
	FakeTextEdit textEdit;
	FakePopupMenu popupMenu;
	FakeFileDialog fileDialog;
	gmpi::drawing::Color openedOn{};

	gmpi::ReturnCode createTextEdit(const gmpi::drawing::Rect*, gmpi::api::IUnknown** returnTextEdit) override
	{
		*returnTextEdit = static_cast<gmpi::api::ITextEdit*>(&textEdit);
		return gmpi::ReturnCode::Ok;
	}
	gmpi::ReturnCode createPopupMenu(const gmpi::drawing::Rect*, gmpi::api::IUnknown** returnPopupMenu) override
	{
		*returnPopupMenu = static_cast<gmpi::api::IPopupMenu*>(&popupMenu);
		return gmpi::ReturnCode::Ok;
	}
	gmpi::ReturnCode createKeyListener(const gmpi::drawing::Rect*, gmpi::api::IUnknown**) override { return gmpi::ReturnCode::NoSupport; }
	gmpi::ReturnCode createFileDialog(int32_t, gmpi::api::IUnknown** returnDialog) override
	{
		*returnDialog = static_cast<gmpi::api::IFileDialog*>(&fileDialog);
		return gmpi::ReturnCode::Ok;
	}
	gmpi::ReturnCode createStockDialog(int32_t, const char*, const char*, gmpi::api::IUnknown**) override { return gmpi::ReturnCode::NoSupport; }
	gmpi::ReturnCode createColorDialog(gmpi::drawing::Color initialColor, gmpi::api::IUnknown** returnDialog) override
	{
		openedOn = initialColor;
		*returnDialog = static_cast<gmpi::api::IColorDialog*>(&dialog);
		return gmpi::ReturnCode::Ok;
	}

	GMPI_QUERYINTERFACE_METHOD(gmpi::api::IDialogHost);
	GMPI_REFCOUNT_NO_DELETE
};

// A swatch shows its colour; a click opens the picker on it, and the colour picked reaches 'commit', even after a rebuild.
TEST_F(TestUI, ColorSwatchPickReachesCommitAfterARebuild)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	const gmpi::drawing::Color red{ 1.0f, 0.0f, 0.0f };
	const gmpi::drawing::Color blue{ 0.0f, 0.0f, 1.0f };

	std::vector<gmpi::drawing::Color> committed;
	gmpi::ui::ColorSwatch swatch(red, [&](gmpi::drawing::Color c) { committed.push_back(c); });
	EXPECT_TRUE(swatch.view->value.get() == red);
	EXPECT_FALSE(swatch.view->mixed);
	swatch.view->setBounds({ 0.0f, 0.0f, 100.0f, 20.0f });

	FakeDialogHost host;
	gmpi_forms::Environment env;
	env.dialogHost = &host;

	gmpi::forms::primitive::Canvas canvas;
	swatch.view->Render(&env, canvas);

	ASSERT_EQ(1u, canvas.mouseTargets.size());
	auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
	ASSERT_NE(nullptr, target);
	EXPECT_FLOAT_EQ(100.0f, target->bounds.right) << "it fills its bounds";

	target->onPointerDown_callback(nullptr);
	EXPECT_TRUE(host.openedOn == red);
	ASSERT_FALSE(host.dialog.callback.isNull());

	builder.childViews.clear(); // the form rebuilt while the picker was open
	host.dialog.callback->onComplete(gmpi::ReturnCode::Ok, blue);
	ASSERT_EQ(1u, committed.size());
	EXPECT_TRUE(committed[0] == blue);

	host.dialog.callback->onComplete(gmpi::ReturnCode::Cancel, red);
	EXPECT_EQ(1u, committed.size()) << "a cancel isn't a pick";
}

// With no single colour to show, it shows a dash.
TEST_F(TestUI, ColorSwatchWithNoValueIsMixed)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	gmpi::ui::ColorSwatch swatch(std::nullopt, {});
	EXPECT_TRUE(swatch.view->mixed);
}

struct AskingColor : public gmpi_forms::State<gmpi::drawing::Color>
{
	std::vector<gmpi::drawing::Color> asked;

	void request(const gmpi::drawing::Color& v) override
	{
		asked.push_back(v);
	}
};

// Bound to a State, the colour picked is asked of it, even after a rebuild. Once the State is gone, the pick is dropped.
TEST_F(TestUI, ColorSwatchPickAsksItsState)
{
	const gmpi::drawing::Color red{ 1.0f, 0.0f, 0.0f };
	const gmpi::drawing::Color blue{ 0.0f, 0.0f, 1.0f };

	FakeDialogHost host;
	gmpi_forms::Environment env;
	env.dialogHost = &host;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	// click a swatch showing 'color', which opens the picker.
	const auto open = [&](gmpi_forms::State<gmpi::drawing::Color>& color)
		{
			gmpi::ui::ColorSwatch swatch(color);
			swatch.view->setBounds({ 0.0f, 0.0f, 20.0f, 20.0f });

			gmpi::forms::primitive::Canvas canvas;
			swatch.view->Render(&env, canvas);

			ASSERT_EQ(1u, canvas.mouseTargets.size());
			auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
			ASSERT_NE(nullptr, target);

			host.dialog.callback = {};
			target->onPointerDown_callback(nullptr);
			ASSERT_FALSE(host.dialog.callback.isNull());
		};

	auto asking = std::make_unique<AskingColor>();
	asking->set(red);
	open(*asking);
	EXPECT_TRUE(host.openedOn == red) << "the picker opens on the colour shown";

	builder.childViews.clear(); // the form rebuilt while the picker was open
	host.dialog.callback->onComplete(gmpi::ReturnCode::Ok, blue);
	ASSERT_EQ(1u, asking->asked.size()) << "the pick didn't reach the State after a rebuild";
	EXPECT_TRUE(asking->asked[0] == blue);
	EXPECT_TRUE(asking->get() == red) << "it shows nothing new until the model says so";

	host.dialog.callback->onComplete(gmpi::ReturnCode::Cancel, red);
	EXPECT_EQ(1u, asking->asked.size()) << "a cancel isn't a pick";

	// the State is gone before the picker answers.
	open(*asking);
	builder.childViews.clear();
	asking.reset();
	host.dialog.callback->onComplete(gmpi::ReturnCode::Ok, blue);

	// a plain State stores the colour picked.
	gmpi_forms::State<gmpi::drawing::Color> plain{ red };
	open(plain);
	host.dialog.callback->onComplete(gmpi::ReturnCode::Ok, blue);
	EXPECT_TRUE(plain.get() == blue);
	builder.childViews.clear();
}

TEST_F(TestUI, TickBoxInALabeledRowIsASquareAtTheLeftOfItsCell)
{
	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	gmpi::ui::PageStyle style;
	style.scrolls = false;

	gmpi::ui::builder::TickBox* tick{};
	gmpi::ui::builder::TextLabelView* label{};
	{
		gmpi::ui::Page page({ 0.0f, 0.0f, 200.0f, 100.0f }, style);
		gmpi::ui::LabeledRow row;
		label = gmpi::ui::Label("Enabled").view;
		tick = gmpi::ui::TickBox(true, {}).view;
	}
	builder.doChildLayout();

	const auto box = tick->getBounds();
	EXPECT_FLOAT_EQ(style.rowHeight, getWidth(box));
	EXPECT_FLOAT_EQ(style.rowHeight, getHeight(box));
	EXPECT_FLOAT_EQ(label->getBounds().right + style.gap, box.left);
	EXPECT_FLOAT_EQ(label->getBounds().top, box.top);
}

// shows a model's value: an entry asks the model, and nothing is stored here.
struct AskingState : public gmpi_forms::State<bool>
{
	std::vector<bool> asked;

	void request(const bool& v) override
	{
		asked.push_back(v);
	}
};

TEST_F(TestUI, ToggleSwitchClickAsksItsState)
{
	gmpi_forms::State<bool> plain;
	AskingState asking;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	const auto click = [](gmpi::ui::builder::ToggleSwitch* view)
		{
			view->setBounds({ 0.0f, 0.0f, 100.0f, 20.0f });

			gmpi_forms::Environment env;
			gmpi::forms::primitive::Canvas canvas;
			view->Render(&env, canvas);

			ASSERT_EQ(1u, canvas.mouseTargets.size());
			auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
			ASSERT_NE(nullptr, target);
			target->onPointerDown_callback(nullptr);
		};

	gmpi::ui::ToggleSwitch stores("Plain", plain);
	click(stores.view);
	EXPECT_TRUE(plain.get()) << "a plain State stores the entry";

	gmpi::ui::ToggleSwitch asks("Asking", asking);
	click(asks.view);
	EXPECT_EQ(std::vector<bool>{ true }, asking.asked);
	EXPECT_FALSE(asks.view->value.get()) << "it shows nothing new until the model says so";

	asking.set(true); // the model's answer
	EXPECT_TRUE(asks.view->value.get());

	// its own validateAndSave takes the click instead
	std::vector<bool> saved;
	asks.view->validateAndSave = [&](bool v) { saved.push_back(v); };
	click(asks.view);
	EXPECT_EQ(std::vector<bool>{ false }, saved);
	EXPECT_EQ(1u, asking.asked.size());
}

// an empty control still shows on a page of the controls' own colour.
TEST_F(TestUI, ControlsAreOutlined)
{
	gmpi_forms::State<bool> off;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	const auto outlineAlpha = [](gmpi::ui::builder::View& view) -> float
		{
			view.setBounds({ 0.0f, 0.0f, 100.0f, 20.0f });

			gmpi_forms::Environment env;
			gmpi::forms::primitive::Canvas canvas;
			view.Render(&env, canvas);

			for (auto& visual : canvas.visuals)
			{
				if (auto box = dynamic_cast<gmpi::forms::primitive::RoundedRectangle*>(visual.get()))
					return box->style->strokeColor.a;
			}
			return 0.0f;
		};

	gmpi::ui::ToggleSwitch toggle("Instrument", off);
	EXPECT_GT(outlineAlpha(*toggle.view), 0.0f);

	gmpi::ui::builder::TickBox tick(off);
	EXPECT_GT(outlineAlpha(tick), 0.0f);

	gmpi_forms::State<std::string> empty;
	gmpi::ui::builder::TextEditView edit;
	edit.text.setSource(&empty);
	EXPECT_GT(outlineAlpha(edit), 0.0f);

	gmpi_forms::State<std::string> choices;
	gmpi_forms::State<int32_t> choice;
	gmpi::ui::builder::ComboBoxView combo;
	combo.enum_list.setSource(&choices);
	combo.enum_value.setSource(&choice);
	EXPECT_GT(outlineAlpha(combo), 0.0f);

	gmpi::ui::builder::FileBrowseButtonView browse({});
	browse.value.setSource(&empty);
	EXPECT_GT(outlineAlpha(browse), 0.0f);
}

// shows a model's text: an entry asks the model, and nothing is stored here.
struct AskingText : public gmpi_forms::State<std::string>
{
	std::vector<std::string> asked;

	void request(const std::string& v) override
	{
		asked.push_back(v);
	}
};

struct FakeVisualParent : public gmpi::forms::primitive::IVisualParent
{
	gmpi::forms::primitive::displayList list;

	void Invalidate(gmpi::drawing::Rect) const override {}
	gmpi_forms::Environment* getEnvironment() override { return {}; }
	gmpi::forms::primitive::displayList& getDisplayList() override { return list; }
	gmpi::drawing::Matrix3x2 getTransform() const override { return {}; }
};

TEST_F(TestUI, TextEditEntryAsksItsState)
{
	gmpi_forms::State<std::string> plain{ "before" };
	AskingText asking;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	FakeDialogHost host;
	gmpi_forms::Environment env;
	env.dialogHost = &host;
	FakeVisualParent parent;

	// click the box, which opens the editor.
	const auto open = [&](gmpi::ui::builder::TextEditView* view)
		{
			view->setBounds({ 0.0f, 0.0f, 100.0f, 20.0f });

			gmpi::forms::primitive::Canvas canvas;
			view->Render(&env, canvas);
			for (auto& visual : canvas.visuals)
				visual->parent = &parent;

			ASSERT_EQ(1u, canvas.mouseTargets.size());
			auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
			ASSERT_NE(nullptr, target);

			host.textEdit.callback = {};
			target->onPointerDown_callback(nullptr);
			ASSERT_FALSE(host.textEdit.callback.isNull());
		};

	// type 'entry' into the editor, and end the edit.
	const auto enter = [&](const char* entry)
		{
			host.textEdit.callback->onChanged(entry);
			host.textEdit.callback->onComplete(gmpi::ReturnCode::Ok);
		};

	const auto type = [&](gmpi::ui::builder::TextEditView* view, const char* entry)
		{
			open(view);
			enter(entry);
		};

	gmpi::ui::TextEdit stores(plain);
	type(stores.view, "typed");
	EXPECT_EQ("typed", plain.get()) << "a plain State stores the entry";

	gmpi::ui::TextEdit asks(asking);
	type(asks.view, "typed");
	EXPECT_EQ(std::vector<std::string>{ "typed" }, asking.asked);
	EXPECT_EQ("", asks.view->text.get()) << "it shows nothing new until the model says so";

	// its own validateAndSave takes the entry instead
	std::vector<std::string> saved;
	gmpi::ui::TextEdit saves(asking, [&](const std::string& v) { saved.push_back(v); });
	type(saves.view, "again");
	EXPECT_EQ(std::vector<std::string>{ "again" }, saved);
	EXPECT_EQ(1u, asking.asked.size());

	// the edit ends after a rebuild took the box: the entry still reaches its State.
	gmpi::ui::TextEdit later(asking);
	open(later.view);
	builder.childViews.clear();
	enter("later");
	EXPECT_EQ((std::vector<std::string>{ "typed", "later" }), asking.asked) << "the entry was lost in the rebuild";

	// a State gone before the edit ends asks nothing.
	auto doomed = std::make_unique<AskingText>();
	gmpi::ui::TextEdit gone(*doomed);
	open(gone.view);
	builder.childViews.clear();
	doomed.reset();
	enter("lost");
}

struct AskingChoice : public gmpi_forms::State<int32_t>
{
	std::vector<int32_t> asked;

	void request(const int32_t& v) override
	{
		asked.push_back(v);
	}
};

TEST_F(TestUI, ComboBoxChoiceAsksItsState)
{
	gmpi_forms::State<std::string> list{ "Sine=10,Saw=20,Square=30" };
	AskingChoice asking;

	FakeDialogHost host;
	gmpi_forms::Environment env;
	env.dialogHost = &host;
	FakeVisualParent parent;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	gmpi::ui::ComboBox combo(list, asking);
	combo.view->setBounds({ 0.0f, 0.0f, 100.0f, 20.0f });

	gmpi::forms::primitive::Canvas canvas;
	combo.view->Render(&env, canvas);
	for (auto& visual : canvas.visuals)
		visual->parent = &parent;

	ASSERT_EQ(1u, canvas.mouseTargets.size());
	auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
	ASSERT_NE(nullptr, target);
	target->onPointerDown_callback(nullptr);

	ASSERT_EQ(3u, host.popupMenu.items.size());
	host.popupMenu.items[1].callback->onComplete(gmpi::ReturnCode::Ok, host.popupMenu.items[1].id); // Saw

	EXPECT_EQ(std::vector<int32_t>{ 20 }, asking.asked);
	EXPECT_EQ(0, combo.view->enum_value.get()) << "it shows nothing new until the model says so";
}

// counts its owners: a real list with none is deleted.
struct CountedPopupMenu : public FakePopupMenu
{
	int32_t owners{};

	int32_t addRef() override { return ++owners; }
	int32_t release() override { return --owners; }
};

struct CountedMenuHost : public FakeDialogHost
{
	CountedPopupMenu menu;

	gmpi::ReturnCode createPopupMenu(const gmpi::drawing::Rect*, gmpi::api::IUnknown** returnPopupMenu) override
	{
		menu.addRef();
		*returnPopupMenu = static_cast<gmpi::api::IPopupMenu*>(&menu);
		return gmpi::ReturnCode::Ok;
	}
};

// asked for a choice, it rebuilds the view.
struct RebuildingChoice : public gmpi_forms::State<int32_t>
{
	gmpi::ui::builder::ViewParent* views{};

	void request(const int32_t&) override
	{
		views->clear();
	}
};

// A choice may rebuild the view, the combo with it: its list outlasts the callback that is called from it.
TEST_F(TestUI, ComboBoxChoiceMayRebuildItsView)
{
	gmpi_forms::State<std::string> list{ "Sine=10,Saw=20" };
	RebuildingChoice choice;

	CountedMenuHost host;
	gmpi_forms::Environment env;
	env.dialogHost = &host;
	FakeVisualParent parent;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;
	choice.views = &builder;

	gmpi::ui::ComboBox combo(list, choice);
	combo.view->setBounds({ 0.0f, 0.0f, 100.0f, 20.0f });

	gmpi::forms::primitive::Canvas canvas;
	combo.view->Render(&env, canvas);
	for (auto& visual : canvas.visuals)
		visual->parent = &parent;

	ASSERT_EQ(1u, canvas.mouseTargets.size());
	auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
	ASSERT_NE(nullptr, target);
	target->onPointerDown_callback(nullptr);
	ASSERT_EQ(1, host.menu.owners) << "the combo's";

	ASSERT_EQ(2u, host.menu.items.size());
	host.menu.items[1].callback->onComplete(gmpi::ReturnCode::Ok, host.menu.items[1].id);

	EXPECT_TRUE(builder.childViews.empty()) << "the choice didn't rebuild the view";
	EXPECT_EQ(1, host.menu.owners) << "the list was let go under its own callback";
}

// The list answers when it closes, perhaps after a rebuild took the combo: the choice still reaches its State, read from the list shown.
TEST_F(TestUI, ComboBoxChoiceOutlivesARebuild)
{
	gmpi_forms::State<std::string> list{ "Sine=10,Saw=20" };
	AskingChoice asking;

	CountedMenuHost host;
	gmpi_forms::Environment env;
	env.dialogHost = &host;
	FakeVisualParent parent;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	// click a combo showing 'value', which opens its list.
	const auto open = [&](gmpi_forms::State<int32_t>& value)
		{
			gmpi::ui::ComboBox combo(list, value);
			combo.view->setBounds({ 0.0f, 0.0f, 100.0f, 20.0f });

			gmpi::forms::primitive::Canvas canvas;
			combo.view->Render(&env, canvas);
			for (auto& visual : canvas.visuals)
				visual->parent = &parent;

			ASSERT_EQ(1u, canvas.mouseTargets.size());
			auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
			ASSERT_NE(nullptr, target);

			host.menu.items.clear();
			target->onPointerDown_callback(nullptr);
			ASSERT_EQ(2u, host.menu.items.size());
		};

	open(asking);
	builder.childViews.clear(); // the form rebuilt while the list was open
	list.set("Square=30,Triangle=40"); // and what it lists changed
	host.menu.items[1].callback->onComplete(gmpi::ReturnCode::Ok, host.menu.items[1].id); // Saw
	EXPECT_EQ(std::vector<int32_t>{ 20 }, asking.asked) << "the choice was lost in the rebuild, or read from a list it didn't show";

	// a State gone before the list answers asks nothing.
	auto doomed = std::make_unique<AskingChoice>();
	open(*doomed);
	builder.childViews.clear();
	doomed.reset();
	host.menu.items[0].callback->onComplete(gmpi::ReturnCode::Ok, host.menu.items[0].id);
}

TEST_F(TestUI, TickBoxClickAsksItsState)
{
	AskingState asking;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	auto owned = std::make_unique<gmpi::ui::builder::TickBox>(asking);
	auto* tick = owned.get();
	builder.push_back(std::move(owned));
	tick->setBounds({ 0.0f, 0.0f, 20.0f, 20.0f });

	gmpi_forms::Environment env;
	gmpi::forms::primitive::Canvas canvas;
	tick->Render(&env, canvas);

	ASSERT_EQ(1u, canvas.mouseTargets.size());
	auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
	ASSERT_NE(nullptr, target);
	target->onPointerDown_callback(nullptr);

	EXPECT_EQ(std::vector<bool>{ true }, asking.asked);
	EXPECT_FALSE(tick->value.get());
}

TEST_F(TestUI, FileBrowsePickAsksItsState)
{
	gmpi_forms::State<std::string> plain{ "C:/sounds/kick.wav" };
	AskingText asking;

	FakeDialogHost host;
	gmpi_forms::Environment env;
	env.dialogHost = &host;

	gmpi::ui::builder::ViewParent builder;
	gmpi::ui::builder::ThreadLocalCurrentBuilder = &builder;

	const auto button = [&](gmpi_forms::State<std::string>& value)
		{
			auto owned = std::make_unique<gmpi::ui::builder::FileBrowseButtonView>(gmpi::drawing::Rect{ 0.0f, 0.0f, 20.0f, 20.0f });
			auto* view = owned.get();
			view->value.setSource(&value);
			builder.push_back(std::move(owned));
			return view;
		};

	// click the button, which opens the dialog.
	const auto open = [&](gmpi::ui::builder::FileBrowseButtonView* view)
		{
			gmpi::forms::primitive::Canvas canvas;
			view->Render(&env, canvas);

			ASSERT_EQ(1u, canvas.mouseTargets.size());
			auto* target = dynamic_cast<gmpi::forms::primitive::RectangleMouseTarget*>(canvas.mouseTargets[0].get());
			ASSERT_NE(nullptr, target);

			host.fileDialog.callback = {};
			target->onPointerDown_callback(nullptr);
			ASSERT_FALSE(host.fileDialog.callback.isNull());
		};

	// then pick 'path' in it. No path: cancel it.
	const auto pick = [&](gmpi::ui::builder::FileBrowseButtonView* view, const char* path)
		{
			open(view);
			host.fileDialog.callback->onComplete(path ? gmpi::ReturnCode::Ok : gmpi::ReturnCode::Cancel, path ? path : "");
		};

	auto* stores = button(plain);
	pick(stores, "C:/sounds/snare.wav");
	EXPECT_EQ("kick.wav", host.fileDialog.filename) << "the dialog opens on the file shown";
	EXPECT_EQ("C:/sounds/snare.wav", plain.get()) << "a plain State stores the file picked";

	auto* asks = button(asking);
	pick(asks, nullptr);
	EXPECT_TRUE(asking.asked.empty()) << "a cancelled dialog asks nothing";

	pick(asks, "C:/sounds/hat.wav");
	EXPECT_EQ(std::vector<std::string>{ "C:/sounds/hat.wav" }, asking.asked);
	EXPECT_EQ("", asks->value.get()) << "it shows nothing new until the model says so";

	// its own validateAndSave takes the file instead
	std::vector<std::string> saved;
	asks->validateAndSave = [&](const std::string& v) { saved.push_back(v); };
	pick(asks, "C:/sounds/clap.wav");
	EXPECT_EQ(std::vector<std::string>{ "C:/sounds/clap.wav" }, saved);
	EXPECT_EQ(1u, asking.asked.size());

	// the dialog answers when it closes, perhaps after a rebuild took the button.
	open(asks);
	builder.childViews.clear();
	host.fileDialog.callback->onComplete(gmpi::ReturnCode::Ok, "C:/sounds/tom.wav");
	EXPECT_EQ((std::vector<std::string>{ "C:/sounds/clap.wav", "C:/sounds/tom.wav" }), saved) <<"the file picked was lost in the rebuild";

	open(button(asking));
	builder.childViews.clear();
	host.fileDialog.callback->onComplete(gmpi::ReturnCode::Ok, "C:/sounds/ride.wav");
	EXPECT_EQ((std::vector<std::string>{ "C:/sounds/hat.wav", "C:/sounds/ride.wav" }), asking.asked) << "the file picked was lost in the rebuild";

	// a State gone before the dialog answers asks nothing.
	auto doomed = std::make_unique<AskingText>();
	open(button(*doomed));
	builder.childViews.clear();
	doomed.reset();
	host.fileDialog.callback->onComplete(gmpi::ReturnCode::Ok, "C:/sounds/crash.wav");
}

} // namespace UnitTestSynthEdit

