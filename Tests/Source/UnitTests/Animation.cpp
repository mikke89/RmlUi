#include "../../../Source/Core/TransformState.h"
#include "../../../Source/Core/TransformUtilities.h"
#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include "../Common/TypesToString.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Transform.h>
#include <RmlUi/Core/TransformPrimitive.h>
#include <doctest.h>
#include <float.h>

using namespace Rml;

static const String document_decorator_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			left: 0;
			top: 0;
			right: 0;
			bottom: 0;
		}

		@decorator from_rule : horizontal-gradient { %s }
		@decorator to_rule: horizontal-gradient{ %s }

		@keyframes mix {
			from { %s: %s; }
			to   { %s: %s; }
		}
		div {
			background: #333;
			height: 64px;
			width: 64px;
			animation: mix 0.1s;
		}
	</style>
</head>

<body>
	<div/>
</body>
</rml>
)";

TEST_CASE("animation.decorator")
{
	struct Test {
		String from_rule;
		String to_rule;
		String from;
		String to;
		String expected_25p; // expected interpolated value at 25% progression
	};

	Vector<Test> tests{
		// Only standard declaration
		{
			"",
			"",

			"horizontal-gradient(transparent transparent)",
			"horizontal-gradient(white white)",

			"horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f)",
		},
		{
			"",
			"",

			"horizontal-gradient(transparent transparent) border-box",
			"horizontal-gradient(white white) border-box",

			"horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f) border-box",
		},
		{
			"",
			"",

			"none",
			"horizontal-gradient(transparent transparent)",

			"horizontal-gradient(horizontal #dcdcdcbf #dcdcdcbf)",
		},
		{
			"",
			"",

			"none",
			"horizontal-gradient(transparent transparent), horizontal-gradient(transparent transparent)",

			"horizontal-gradient(horizontal #dcdcdcbf #dcdcdcbf), horizontal-gradient(horizontal #dcdcdcbf #dcdcdcbf)",
		},
		{
			"",
			"",

			"horizontal-gradient(transparent transparent), horizontal-gradient(transparent transparent)",
			"none",

			"horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f), horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f)",
		},

		/// Only rule declaration
		{
			"start-color: transparent; stop-color: transparent;",
			"start-color: white; stop-color: white;",

			"from_rule",
			"to_rule",

			"horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f)",
		},
		{
			"",
			"start-color: transparent; stop-color: transparent;",

			"from_rule",
			"to_rule",

			"horizontal-gradient(horizontal #dcdcdcbf #dcdcdcbf)",
		},
		{
			"start-color: transparent; stop-color: transparent;",
			"",

			"from_rule",
			"to_rule",

			"horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f)",
		},

		/// Mix rule and standard declaration
		{
			"start-color: transparent; stop-color: transparent;",
			"",

			"from_rule",
			"horizontal-gradient(white white)",

			"horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f)",
		},
		{
			"",
			"start-color: transparent; stop-color: transparent;",

			"none",
			"to_rule",

			"horizontal-gradient(horizontal #dcdcdcbf #dcdcdcbf)",
		},
		{
			"start-color: transparent; stop-color: transparent;",
			"",

			"from_rule",
			"none",

			"horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f)",
		},
		{
			"",
			"",

			"from_rule, to_rule",
			"horizontal-gradient(transparent transparent), horizontal-gradient(transparent transparent)",

			"horizontal-gradient(horizontal #dcdcdcbf #dcdcdcbf), horizontal-gradient(horizontal #dcdcdcbf #dcdcdcbf)",
		},
		{
			"",
			"",

			"horizontal-gradient(transparent transparent), horizontal-gradient(transparent transparent)",
			"from_rule, to_rule",

			"horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f), horizontal-gradient(horizontal #7f7f7f3f #7f7f7f3f)",
		},

		// Standard declaration of linear gradients (consider string conversion a best-effort for now)
		{
			"",
			"",

			"linear-gradient(transparent, transparent)",
			"linear-gradient(white, white)",

			"linear-gradient(180deg unspecified unspecified unspecified #7d7d7d3f, #7d7d7d3f)",
		},
		{
			"",
			"",

			"linear-gradient(0deg, transparent, transparent)",
			"linear-gradient(180deg, white, white)",

			"linear-gradient(45deg unspecified unspecified unspecified #7d7d7d3f, #7d7d7d3f)",
		},
		{
			"",
			"",

			"linear-gradient(105deg, #000000 0%, #ff0000 100%)",
			"linear-gradient(105deg, #ffffff 20%, #00ff00 60%)",

			"linear-gradient(105deg unspecified unspecified unspecified #7f7f7f 5%, #dc7f00 90%)",
		},
		{
			"",
			"",

			"linear-gradient(105deg, #000000 0%, #ff0000 50%, #ff00ff 100%)",
			"linear-gradient(105deg, #ffffff 0%, #ffffff 10%, #ffffff 100%)",

			"linear-gradient(105deg unspecified unspecified unspecified #7f7f7f 0%, #ff7f7f 40%, #ff7fff 100%)",
		},
		{
			"",
			"",

			"linear-gradient(105deg, #000000 10px, #ff0000 100px)",
			"linear-gradient(105deg, #ffffff 30dp, #00ff00 1in)", // assumes dp-ratio == 1

			"linear-gradient(105deg unspecified unspecified unspecified #7f7f7f 15px, #dc7f00 99px)",
		},
		{
			"",
			"",

			"linear-gradient(to right, transparent, transparent)",
			"linear-gradient(270deg, transparent, transparent)",

			// We don't really handle mixing direction keywords and angles here, the output will not be what one might expect.
			"linear-gradient(202.5deg to right unspecified #00000000, #00000000)",
		},
		{
			"",
			"",

			"linear-gradient(to right, transparent, transparent)",
			"linear-gradient(to left, transparent, transparent)",

			// This will effectively evaluate to "to right" with angle being ignored, resulting in discrete interpolation. Not ideal.
			"linear-gradient(180deg to right unspecified #00000000, #00000000)",
		},
		{
			"",
			"",

			"linear-gradient(#000000 0%, #ffffff 100%)",
			"repeating-linear-gradient(#000000 0%, #ffffff 100%)",

			"linear-gradient(#000000 0%, #ffffff 100%)",
		},
	};

	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();

	for (const String property_str : {"decorator", "mask-image"})
	{
		for (const Test& test : tests)
		{
			const double t_final = 0.1;

			system_interface->SetManualTime(0.0);
			String document_rml = Rml::CreateString(document_decorator_rml.c_str(), test.from_rule.c_str(), test.to_rule.c_str(),
				property_str.c_str(), test.from.c_str(), property_str.c_str(), test.to.c_str());

			ElementDocument* document = context->LoadDocumentFromMemory(document_rml, "assets/");
			Element* element = document->GetChild(0);

			document->Show();
			TestsShell::RenderLoop();

			system_interface->SetManualTime(0.25 * t_final);
			TestsShell::RenderLoop();

			CAPTURE(property_str);
			CAPTURE(test.from);
			CAPTURE(test.to);
			CHECK(element->GetProperty<String>(property_str) == test.expected_25p);

			document->Close();
		}
	}

	TestsShell::ShutdownShell();
}

static const String document_filter_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			left: 0;
			top: 0;
			right: 0;
			bottom: 0;
		}
		@keyframes mix {
			from { %s: %s; }
			to   { %s: %s; }
		}
		div {
			background: #333;
			height: 64px;
			width: 64px;
			decorator: image(high_scores_alien_1.tga);
			animation: mix 0.1s;
		}
	</style>
</head>

<body>
	<div/>
</body>
</rml>
)";

TEST_CASE("animation.filter")
{
	struct Test {
		String from;
		String to;
		String expected_25p; // expected interpolated value at 25% progression
	};

	Vector<Test> tests{
		{
			"blur( 0px)",
			"blur(40px)",
			"blur(10px)",
		},
		{
			"blur(10px)",
			"blur(25dp)", // assumes dp-ratio == 2
			"blur(20px)",
		},
		{
			"blur(40px)",
			"none",
			"blur(30px)",
		},
		{
			"none",
			"blur(40px)",
			"blur(10px)",
		},
		{
			"drop-shadow(#000 30px 20px 0px)",
			"drop-shadow(#f00 30px 20px 4px)", // colors interpolated in linear space
			"drop-shadow(#7f0000 30px 20px 1px)",
		},
		{
			"opacity(0) brightness(2)",
			"none",
			"opacity(0.25) brightness(1.75)",
		},
		{
			"opacity(0) brightness(0)",
			"opacity(0.5)",
			"opacity(0.125) brightness(0.25)",
		},
		{
			"opacity(0.5)",
			"opacity(0) brightness(0)",
			"opacity(0.375) brightness(0.75)",
		},
		{
			"opacity(0) brightness(0)",
			"brightness(1) opacity(0.5)", // discrete interpolation due to non-matching types
			"opacity(0) brightness(0)",
		},
		{
			"none", // Test initial values of various filters.
			"brightness(2.00) contrast(2.00) grayscale(1.00) hue-rotate(4rad) invert(1.00) opacity(0.00) sepia(1.00) saturate(2.00)",
			"brightness(1.25) contrast(1.25) grayscale(0.25) hue-rotate(1rad) invert(0.25) opacity(0.75) sepia(0.25) saturate(1.25)",
		},
	};

	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();
	context->SetDensityIndependentPixelRatio(2.0f);

	for (const char* property_str : {"filter", "backdrop-filter"})
	{
		for (const Test& test : tests)
		{
			const double t_final = 0.1;

			system_interface->SetManualTime(0.0);
			String document_rml = Rml::CreateString(document_filter_rml.c_str(), property_str, test.from.c_str(), property_str, test.to.c_str());

			ElementDocument* document = context->LoadDocumentFromMemory(document_rml, "assets/");
			Element* element = document->GetChild(0);

			document->Show();

			system_interface->SetManualTime(0.25 * t_final);
			TestsShell::RenderLoop();

			CHECK_MESSAGE(element->GetProperty<String>(property_str) == test.expected_25p, property_str, " from: ", test.from, ", to: ", test.to);

			document->Close();
		}
	}

	TestsShell::ShutdownShell();
}

TEST_CASE("animation.case_sensitivity")
{
	static const String document_rml_template = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			left: 0;
			top: 0;
			right: 0;
			bottom: 0;
		}
		@keyframes %s {
			to { visibility: visible; }
		}
		div {
			width: 300dp;
			height: 300dp;
			visibility: hidden;
			background-color: #666;
			animation: 1.5s %s;
		}
	</style>
</head>

<body>
	<div/>
</body>
</rml>
)";

	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();

	struct TestCase {
		String keyframe_name;
		String animation_name;
		bool expected_visible_end;
	};

	const Vector<TestCase> test_cases = {
		// TODO: Make name-lookups case sensitive:
		{"mix", "Mix", false},
		{"Mix", "mix", false},

		{"show", "show", true},
		{"Show", "Show", true},
	};

	for (const auto& test_case : test_cases)
	{
		system_interface->SetManualTime(0.0);
		INFO("@keyframes: ", test_case.keyframe_name);
		INFO("animation: ", test_case.animation_name);

		const String document_rml = CreateString(document_rml_template.c_str(), test_case.keyframe_name.c_str(), test_case.animation_name.c_str());
		ElementDocument* document = context->LoadDocumentFromMemory(document_rml, "assets/");
		Element* element = document->GetChild(0);
		document->Show();
		REQUIRE(element->IsVisible() == false);

		constexpr double t_end = 1.0;
		constexpr double dt = 0.1;
		double t = 0;
		while (t < t_end)
		{
			t += dt;
			system_interface->SetManualTime(t);
			context->Update();
		}

		CHECK(element->IsVisible() == test_case.expected_visible_end);

		document->Close();
	}

	TestsShell::ShutdownShell();
}

TEST_CASE("animation.case_sensitive_distinct_keyframes")
{
	static const String document_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			left: 0;
			top: 0;
			right: 0;
			bottom: 0;
		}
		@keyframes show {
			50%, 100% { opacity: 0.25; }
		}
		@keyframes Show {
			50%, 100% { opacity: 0.5; }
		}
		@keyframes SHOW {
			0%, 25% { opacity: 0.75; }
			75%, 100% { opacity: 1.0; }
		}
		div {
			width: 300dp;
			height: 300dp;
			opacity: 0.0;
			background-color: #666;
		}
		.show-lower {
			animation: 2s show;
		}
		.show-upper {
			animation: 2s Show;
		}
		.show-infinite {
			animation: 0.5s infinite alternate SHOW;
		}
		.show-infinite-upper-keywords {
			animation: 0.5s INFINITE ALTERNATE SHOW;
		}
	</style>
</head>

<body>
	<div/>
</body>
</rml>
)";

	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();

	struct TestCase {
		String class_name;
		float expected_opacity_end;
	};

	const Vector<TestCase> test_cases = {
		{"show-lower", 0.25f},
		{"show-upper", 0.5f},
		{"show-infinite", 0.75f},
		{"show-infinite-upper-keywords", 0.75f},
	};

	for (const auto& test_case : test_cases)
	{
		INFO("Class name: ", test_case.class_name);
		system_interface->SetManualTime(0.0);
		ElementDocument* document = context->LoadDocumentFromMemory(document_rml, "assets/");
		Element* element = document->GetChild(0);
		element->SetClass(test_case.class_name, true);
		document->Show();
		REQUIRE(element->GetProperty<float>("opacity") == 0.f);

		constexpr double t_end = 1.0;
		constexpr double dt = 0.1;
		double t = 0;
		while (t < t_end)
		{
			t += dt;
			system_interface->SetManualTime(t);
			context->Update();
		}

		CHECK(element->GetProperty<float>("opacity") == test_case.expected_opacity_end);

		document->Close();
	}

	TestsShell::ShutdownShell();
}

static const String document_multiple_values_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			left: 0;
			top: 0;
			right: 0;
			bottom: 0;
		}
		@keyframes fade {
			from { opacity: 0; }
			to { opacity: 1; }
		}
		@keyframes colorize {
			from { background-color: #f00; }
			25% { background-color: #0f0; }
			to { background-color: #00f; }
		}
		div {
			width: 300dp;
			height: 300dp;
			background-color: #000;
			animation: 2s fade, 4s 1s colorize;
		}
	</style>
</head>

<body>
	<div/>
</body>
</rml>
)";

TEST_CASE("animation.multiple_values")
{
	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();

	const double dt = 0.1;
	const double t_fade_start = 0;
	const double t_colorize_start = 1;
	const double t_fade_final = 2;
	const double t_colorize_final = 5;

	struct TestCase {
		double time;
		float opacity_min;
		Colourb background_color;
	};
	const std::vector<TestCase> tests = {
		{t_fade_start, 0.f, {0, 0, 0}},
		{t_fade_start + dt, 0.01f, {0, 0, 0}},

		{t_colorize_start - dt, 0.4f, {0, 0, 0}},
		{t_colorize_start, 0.49f, {0, 0, 0}},
		{t_colorize_start + dt, 0.5f, {0xf1, 0x50, 0}},

		{t_fade_final - dt, 0.9f, {0x50, 0xf1, 0}},
		{t_fade_final, 0.99f, {0, 0xfe, 0x00}},
		{t_fade_final + dt, 1.0f, {0, 0xfa, 0x2e}},

		{t_colorize_final - dt, 1.0f, {0, 0x2e, 0xfa}},
		{t_colorize_final, 1.0f, {0, 0, 0xfe}},
		{t_colorize_final + dt, 1.0f, {0, 0, 0}},
	};

	{
		system_interface->SetManualTime(0.0);
		ElementDocument* document = context->LoadDocumentFromMemory(document_multiple_values_rml, "assets/");
		Element* element = document->GetChild(0);

		document->Show();

		double t = 0.f;
		for (const auto& test : tests)
		{
			// Simulate progression in small time steps since animations are constrained to 0.1s maximum step size.
			while (t < test.time)
			{
				t = Math::Min(t + dt, test.time);
				system_interface->SetManualTime(t);
				context->Update();
			}

			INFO("Time: ", test.time);
			CHECK(element->GetProperty<float>("opacity") >= test.opacity_min);
			CHECK(element->GetProperty<Colourb>("background-color") == test.background_color);
		}

		document->Close();
	}

	TestsShell::ShutdownShell();
}

static const String document_animation_multiple_values_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			left: 0;
			top: 0;
			right: 0;
			bottom: 0;
		}
		@keyframes fadein {
			from {
				opacity: 0;
				visibility: hidden;
			}
			to {
				opacity: 1;
				visibility: visible;
			}
		}
		@keyframes fadeout {
			from {
				opacity: 1;
				visibility: visible;
			}
			to {
				opacity: 0;
				visibility: hidden;
			}
		}

		div {
			background-color: #c66;
			width: 300dp;
			height: 300dp;
			margin: auto;
			animation: 1s fadein, 1s 5s fadeout;
		}
	</style>
</head>

<body>
	<div id="div"/>
</body>
</rml>
)";

TEST_CASE("animation.multiple_overlapping")
{
	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();

	const float greater_than_zero = FLT_MIN;

	const double dt = 1.0 / 60.0;
	const double t0 = 0;
	const double t_delta = 0.1;
	const double t_fadein_final = 1;
	const double t_fadeout_start = 5;
	const double t_fadeout_final = 6;

	struct TestCase {
		double time;
		float opacity_min;
		bool is_visible;
	};
	const std::vector<TestCase> tests = {
		{t0, 0.f, true},
		{t0 + t_delta, greater_than_zero, true},
		{t_fadein_final - t_delta, 0.8f, true},
		{t_fadein_final, 1.f, true},
		{t_fadein_final + t_delta, 1.f, true},
		{t_fadeout_start - t_delta, 1.f, true},
		{t_fadeout_start, 1.f, true},
		{t_fadeout_start + t_delta, 0.8f, true},
		{t_fadeout_final - t_delta, greater_than_zero, true},
		{t_fadeout_final, 0.f, false},
		{t_fadeout_final + t_delta, 0.f, false},
	};

	// Currently we don't support animating the same property from multiple animations on the same element, see #608.
	// This test only checks that we submit warnings to the user. Once we support this feature, we can enable more checks in this test.
	{
		system_interface->SetNumExpectedWarnings(2);

		system_interface->SetManualTime(0.0);

		ElementDocument* document = context->LoadDocumentFromMemory(document_animation_multiple_values_rml, "assets/");
		Element* element = document->GetChild(0);

		document->Show();

		TestsShell::RenderLoop();

		double t = 0.f;
		for (const auto& test : tests)
		{
			while (t < test.time)
			{
				t = Math::Min(t + dt, test.time);
				system_interface->SetManualTime(t);
				context->Update();
			}

			INFO("Time: ", test.time);
			(void)(element->GetProperty<float>("opacity") == test.opacity_min);
			(void)(element->IsVisible() == test.is_visible);
		}

		document->Close();
	}

	TestsShell::ShutdownShell();
}

TEST_CASE("transition.display_and_visibility")
{
	// Display and visibility properties have special behavior that make them visible throughout the interpolation duration.
	const String document_rml_template = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			inset: 0;
		}
		div {
			background-color: #c66;
			width: 300dp;
			height: 300dp;
			margin: auto;
			transition: opacity display visibility 1s;
		}
		.hide {
			%s;
			opacity: 0;
		}
	</style>
</head>

<body>
	<div class="hide" id="div"/>
</body>
</rml>
)";

	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();

	String document_rml;

	SUBCASE("display: none")
	{
		document_rml = CreateString(document_rml_template.c_str(), "display: none");
	}
	SUBCASE("visibility")
	{
		document_rml = CreateString(document_rml_template.c_str(), "visibility: hidden");
	}

	const double dt = 1.0 / 60.0;
	const double t_delta = 0.1;
	const double t_fadein0 = 1;
	const double t_fadein1 = 2;
	const double t_fadeout0 = 4;
	const double t_fadeout1 = 5;

	enum class Action { None, Show, Hide };

	struct TestCase {
		double time;
		float opacity;
		bool is_visible;
		Action action = Action::None;
	};
	const std::vector<TestCase> tests = {
		{t_fadein0 - t_delta, 0.f, false},
		{t_fadein0, 0.f, false, Action::Show},
		{t_fadein0 + t_delta, 0.1f, true},
		{t_fadein1 - t_delta, 0.9f, true},
		{t_fadein1, 1.f, true},
		{t_fadein1 + t_delta, 1.f, true},
		{t_fadeout0 - t_delta, 1.f, true},
		{t_fadeout0, 1.f, true, Action::Hide},
		{t_fadeout0 + t_delta, 0.9f, true},
		{t_fadeout1 - t_delta, 0.1f, true},
		{t_fadeout1 + dt, 0.f, false}, // Due to floating-point precision, the animation may end slightly after the exact endtime.
		{t_fadeout1 + t_delta, 0.f, false},
	};

	{
		system_interface->SetManualTime(0.0);

		ElementDocument* document = context->LoadDocumentFromMemory(document_rml, "assets/");
		Element* element = document->GetChild(0);

		document->Show();

		double t = 0.f;
		for (const auto& test : tests)
		{
			while (t < test.time)
			{
				t = Math::Min(t + dt, test.time);
				system_interface->SetManualTime(t);
				TestsShell::RenderLoop(false);
			}

			if (test.action == Action::Show)
				element->SetClass("hide", false);
			else if (test.action == Action::Hide)
				element->SetClass("hide", true);

			context->Update();

			INFO("Time: ", test.time);
			CHECK(element->GetProperty<float>("opacity") == doctest::Approx(test.opacity));
			CHECK(element->IsVisible() == test.is_visible);
		}

		document->Close();
	}

	TestsShell::ShutdownShell();
}

TEST_CASE("animation.transform_interpolation")
{
	static const String document_rml_template = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body { inset: 0; }
		@keyframes move {
			from { transform: %s; }
			to   { transform: %s; }
		}
		div {
			width: 64px;
			height: 64px;
			animation: move 0.1s;
		}
	</style>
</head>

<body>
	<div/>
</body>
</rml>
)";

	struct Test {
		String from;
		String to;
		String expected_midpoint;
	};

	const Vector<Test> tests{
		{
			"translate(0px, 50px)",
			"translate3d(-600px, -200px, -200px) rotate3d(1, 0, 0, 60deg) skewX(-10deg)",
			"translate3d(-300px, -75px, -100px) rotate3d(1, 0, 0, 30deg) skewX(-5deg)",
		},
		{
			"translate3d(-600px, -200px, -200px) rotate3d(1, 0, 0, 60deg) skewX(-10deg)",
			"translate(0px, 50px)",
			"translate3d(-300px, -75px, -100px) rotate3d(1, 0, 0, 30deg) skewX(-5deg)",
		},
		{
			"none",
			"rotate3d(0, 1, 0, 60deg)",
			"rotate3d(0, 1, 0, 30deg)",
		},
		{
			"scale(3)",
			"scale(1) rotate3d(3, 4, 0, 90deg)",
			"scale(2, 2) rotate3d(0.6, 0.8, 0, 45deg)",
		},
	};

	TestsSystemInterface* system_interface = TestsShell::GetTestsSystemInterface();
	Context* context = TestsShell::GetContext();

	for (const Test& test : tests)
	{
		const double t_final = 0.1;

		system_interface->SetManualTime(0.0);
		const String document_rml = CreateString(document_rml_template.c_str(), test.from.c_str(), test.to.c_str());

		ElementDocument* document = context->LoadDocumentFromMemory(document_rml, "assets/");
		document->Show();

		system_interface->SetManualTime(0.5 * t_final);
		context->Update();

		Element* element = document->GetChild(0);
		String transform_str = element->GetProperty<String>("transform");
		CAPTURE(test.from);
		CAPTURE(test.to);
		CAPTURE(transform_str);
		CHECK(transform_str.find("decomposedMatrix3d") == String::npos);
		CHECK(transform_str == test.expected_midpoint);

		document->Close();
	}

	TestsShell::ShutdownShell();
}

static ElementDocument* LoadTransformDocument(Context* context, const String& style = {})
{
	static const String document_rml_template = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body { inset: 0; }
		.box {
			height: 20px;
			transform: translateX(100%);
			transition: transform 0.1s;
		}
		.box.home {
			transform: none;
		}
		#a {
			width: 100px;
		}
		#b {
			width: 300px;
		}
		{:inject_style:}
	</style>
</head>

<body>
	<div class="box" id="a"/>
	<div class="box" id="b"/>
</body>
</rml>
)";
	const Rml::String document_rml = StringUtilities::Replace(document_rml_template, "{:inject_style:}", style);
	ElementDocument* document = context->LoadDocumentFromMemory(document_rml, "assets/");
	document->Show();
	TestsShell::RenderLoop(false);
	return document;
}

static void AdvanceTime(double& time, double duration)
{
	constexpr double dt = 0.025;
	const int num_steps = Math::RoundToInteger(float(duration / dt));
	for (int i = 0; i < num_steps; i++)
	{
		time += dt;
		TestsShell::GetTestsSystemInterface()->SetManualTime(time);
		TestsShell::RenderLoop(false);
	}
}

// Only valid after rendering, since that is when transforms are resolved.
static float GetTranslateX(Element* element)
{
	const TransformState* state = element->GetTransformState();
	const Matrix4f* transform = (state ? state->GetTransform() : nullptr);
	return transform ? transform->GetColumn(3).x : 0.f;
}

static void TransitionHomeAndBack(double& time, Element* element)
{
	element->SetClass("home", true);
	AdvanceTime(time, 0.2);
	REQUIRE(GetTranslateX(element) == doctest::Approx(0));
	element->SetClass("home", false);
	AdvanceTime(time, 0.2);
}

TEST_CASE("animation.transform_shared_keyframes")
{
	Context* context = TestsShell::GetContext();
	double time = 0;
	TestsShell::GetTestsSystemInterface()->SetManualTime(time);

	ElementDocument* document = LoadTransformDocument(context, R"(
		@keyframes slide {
			from { transform: translateX(0%); }
			to { transform: translateX(100%); }
		}
		.box { transform: none; transition: none; }
		.slide { animation: slide 0.1s; }
	)");
	Element* a = document->GetElementById("a");
	Element* b = document->GetElementById("b");

	a->SetClass("slide", true);
	b->SetClass("slide", true);
	TestsShell::RenderLoop(false);
	AdvanceTime(time, 0.05);

	CHECK(GetTranslateX(a) == doctest::Approx(50));
	CHECK(GetTranslateX(b) == doctest::Approx(150));

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("animation.transform_null_property")
{
	// A 'none' transform holds a null pointer, which should be animated like an identity transform.
	Context* context = TestsShell::GetContext();
	double time = 0;
	TestsShell::GetTestsSystemInterface()->SetManualTime(time);

	ElementDocument* document = LoadTransformDocument(context, ".box { transform: none; transition: none; }");
	Element* a = document->GetElementById("a");

	const Property start(TransformPtr{}, Unit::TRANSFORM);
	const Property target = Transform::MakeProperty({Transforms::TranslateX{100.f, Unit::PX}});
	a->Animate("transform", target, 0.1f, Tween{}, 1, true, 0, &start);
	AdvanceTime(time, 0.05);

	CHECK(GetTranslateX(a) == doctest::Approx(50));
	CHECK(start.value.Get<TransformPtr>() == nullptr);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("transition.transform_shared_style")
{
	Context* context = TestsShell::GetContext();
	double time = 0;
	TestsShell::GetTestsSystemInterface()->SetManualTime(time);

	ElementDocument* document = LoadTransformDocument(context);
	Element* a = document->GetElementById("a");
	Element* b = document->GetElementById("b");
	REQUIRE(GetTranslateX(a) == doctest::Approx(100));
	REQUIRE(GetTranslateX(b) == doctest::Approx(300));

	TransitionHomeAndBack(time, a);
	CHECK(GetTranslateX(a) == doctest::Approx(100));

	SUBCASE("Other element")
	{
		CHECK(b->GetProperty("transform")->ToString() == "translateX(100%)");
		TransitionHomeAndBack(time, b);
		CHECK(GetTranslateX(b) == doctest::Approx(300));
	}
	SUBCASE("Resized element")
	{
		a->SetProperty("width", "200px");
		TestsShell::RenderLoop(false);
		CHECK(GetTranslateX(a) == doctest::Approx(200));
	}
	SUBCASE("New document using the same style sheet")
	{
		document->Close();
		TestsShell::RenderLoop(false);
		document = LoadTransformDocument(context);
		CHECK(GetTranslateX(document->GetElementById("b")) == doctest::Approx(300));
	}

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("transition.transform_dp_ratio_change")
{
	String transform;
	SUBCASE("Matching primitives")
	{
		transform = "translateX(50dp)";
	}
	SUBCASE("Decomposed")
	{
		transform = "matrix(1, 0, 0, 1, 0, 0) translateX(50dp)";
	}

	Context* context = TestsShell::GetContext();
	context->SetDensityIndependentPixelRatio(1.f);
	double time = 0;
	TestsShell::GetTestsSystemInterface()->SetManualTime(time);

	ElementDocument* document = LoadTransformDocument(context, ".box { transform: " + transform + "; }");
	Element* a = document->GetElementById("a");
	TransitionHomeAndBack(time, a);
	CHECK(GetTranslateX(a) == doctest::Approx(50));

	context->SetDensityIndependentPixelRatio(2.f);
	TestsShell::RenderLoop(false);
	CHECK(GetTranslateX(a) == doctest::Approx(100));

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("animation.transform_decompose")
{
	const Matrix4f perspective = Matrix4f::Perspective(500.f);
	const Matrix4f translate = Matrix4f::Translate(10.f, -20.f, 100.f);
	const Matrix4f rotate = Matrix4f::Rotate(Vector3f(1.f, 2.f, 3.f).Normalise(), 0.7f);
	const Matrix4f skew = Matrix4f::Skew(0.2f, 0.1f);
	const Matrix4f scale = Matrix4f::Scale(2.f, 3.f, 0.5f);

	const Vector<Matrix4f> tests = {
		Matrix4f::Identity(),
		translate * rotate * skew * scale,
		perspective,
		perspective * translate,
		perspective * rotate,
		perspective * translate * rotate * skew * scale,
		translate * rotate * perspective * scale,
	};

	for (const Matrix4f& matrix : tests)
	{
		CAPTURE(matrix);

		Transforms::DecomposedMatrix4 d;
		REQUIRE(TransformUtilities::Decompose(d, matrix));

		const Matrix4f composed = Matrix4f::Compose(d.translation, d.scale, d.skew, d.perspective, d.quaternion);
		CAPTURE(composed);

		for (int i = 0; i < 4; i++)
		{
			for (int j = 0; j < 4; j++)
				CHECK(composed[i][j] == doctest::Approx(matrix[i][j]).epsilon(1e-4));
		}
	}
}

TEST_CASE("animation.mixed_length_percent")
{
	Context* context = TestsShell::GetContext();
	double time = 0;
	TestsShell::GetTestsSystemInterface()->SetManualTime(time);

	ElementDocument* document = context->LoadDocumentFromMemory(R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body { width: 800px; height: 600px; }
		#parent { width: 400px; height: 100px; }
		#flex { display: flex; width: 400px; height: 60px; }
		#item { box-sizing: border-box; width: 200px; height: 40px; border: 5px #fff; }
	</style>
</head>

<body>
	<div id="parent"><div id="flex"><div id="item"/></div></div>
</body>
</rml>
)");
	document->Show();
	TestsShell::RenderLoop(false);

	Element* flex = document->GetElementById("flex");
	Element* item = document->GetElementById("item");

	auto AnimateHalfway = [&](Element* element, const String& name) {
		const Property start(100.f, Unit::PERCENT);
		REQUIRE(element->Animate(name, Property(0.f, Unit::PX), 1.f, Tween{}, 1, true, 0.f, &start));
		AdvanceTime(time, 0.5);
		return element->GetProperty(name)->ToString();
	};

	SUBCASE("row-gap")
	{
		CHECK(AnimateHalfway(flex, "row-gap") == "50px");
	}
	SUBCASE("column-gap")
	{
		CHECK(AnimateHalfway(flex, "column-gap") == "200px");
	}
	SUBCASE("transform-origin")
	{
		CHECK(AnimateHalfway(item, "transform-origin-x") == "100px");
		CHECK(AnimateHalfway(item, "transform-origin-y") == "20px");
	}
	SUBCASE("perspective-origin")
	{
		CHECK(AnimateHalfway(item, "perspective-origin-x") == "100px");
		CHECK(AnimateHalfway(item, "perspective-origin-y") == "20px");
	}

	document->Close();
	TestsShell::ShutdownShell();
}
