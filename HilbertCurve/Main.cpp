#include "wtaPen.hpp"
#include "wtaRectangle.hpp"

#include <vector>

constexpr auto minOrder(1u);
constexpr auto maxOrder(8u); // 2^8 * 2^8 = 65536 сегментов — уже довольно много
constexpr auto Margin(10);

namespace glob
{
	LRESULT CALLBACK WinProc(HWND, UINT, WPARAM, LPARAM);
}

namespace local
{
	void BuildHilbertPoints(UINT, const wta::Rectangle_t&, std::vector<POINT>&);
	void PaintHilbert(const wta::Paint_t&, const std::vector<POINT>&);
	wta::iPoint_t d2xy(UINT, UINT);
	void rot(UINT, const wta::iPoint_t&, wta::iPoint_t&);
}

// Вспомогательная математика для кривой Гильберта
// d -> (x, y) в квадрате размера n x n, где n = 2^order
// Алгоритм известной обратной нумерации Хильберта (d2xy)
void local::rot(UINT n, const wta::iPoint_t& src, wta::iPoint_t& tgt)
{
	if(src.gety())
	{
		return;
	}

	if(src.getx())
	{
		tgt = -tgt + n - 1;
	}

	tgt.swap();
}

auto local::d2xy(UINT order, UINT d)
-> wta::iPoint_t
{
	wta::iPoint_t tgt;
	const auto n(1u << order);
	auto t(d);

	for(auto i(1u); i < n; i *= 2u)
	{
		const auto half(t / 2u);
		const auto rx(half & 1u);
		const auto tx(t ^ rx);
		const wta::iPoint_t src(rx, tx & 1);
		rot(i, src, tgt);
		tgt += src * i;
		t /= 4u;
	}

	return tgt;
}

// Генерация полилинии кривой Гильберта порядка order
// В координатах пикселей, вписанных в заданный прямоугольник rc
void local::BuildHilbertPoints(UINT order, const wta::Rectangle_t& rect, std::vector<POINT>& out)
{
	out.clear();

	if(order < minOrder)
	{
		return;
	}

	const auto side(1u << order);
	const auto count(static_cast<std::size_t>(std::pow(side, 2)));
	out.reserve(count);

	const auto dimension(rect.getDimension());
	const auto halfdim(dimension / 2);
	const auto size(dimension.min());
	const auto inner(size - 2 * Margin);

	if(inner <= 1)
	{
		return;
	}

	const auto pc(rect.getLeftTop() + halfdim);

	// Подгон квадрата под окно и центрирование
	const auto half(inner / 2);
	const auto corner(pc - half);

	// Размер шага между центрами ячеек
	// Координаты ставим в центры ячеек, чтобы линии были ровными
	const auto step(static_cast<double>(inner) / static_cast<double>(side));
	const auto offset(step / 2.);

	for(UINT d{}; d < count; d++)
	{
		const auto pt(d2xy(order, d));
		wta::Point_t pf(pt);
		pf *= step;
		pf += offset;
		pf += corner;
		out.push_back(pf.getPOINT());
	}
}

void local::PaintHilbert(const wta::Paint_t& pnt, const std::vector<POINT>& points)
{
	pnt.fill();

	if(points.empty())
	{
		return;
	}

	auto hdc(pnt.getHDC());
	const wta::Pen_t pen(hdc);
	Polyline(hdc, points.data(), static_cast<int>(points.size()));
}

LRESULT CALLBACK glob::WinProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	LRESULT ret{};
	auto rebuild(false);
	static RECT rc{};
	static auto order(4u); // начальный порядок кривой
	static std::vector<POINT> points;

	switch(msg)
	{
	case WM_DESTROY:
		PostQuitMessage(0);
		break;

	case WM_KEYDOWN:
		switch(wParam) // +/- Переключать итерации кривой Гильберта
		{
		case VK_ESCAPE:
			PostMessageW(hwnd, WM_CLOSE, wParam, lParam);
			break;

		case VK_ADD:
		case VK_OEM_PLUS:
			if(order < maxOrder)
			{
				++order;
				rebuild = true;
			}
			break;

		case VK_SUBTRACT:
		case VK_OEM_MINUS:
			if(order > minOrder)
			{
				--order;
				rebuild = true;
			}
		}
		break;

	case WM_MOUSEWHEEL: // Переключать итерации кривой Гильберта
		if(const auto delta(static_cast<short>(HIWORD(wParam)));
			delta > 0)
		{
			if(order < maxOrder)
			{
				++order;
				rebuild = true;
			}
		}
		else if(delta < 0)
		{
			if(order > minOrder)
			{
				--order;
				rebuild = true;
			}
		}
		break;

	case WM_PAINT:
		local::PaintHilbert(hwnd, points);
		break;

	case WM_SIZE:
		GetClientRect(hwnd, &rc);
		rebuild = true;
		break;

	default:
		ret = DefWindowProcW(hwnd, msg, wParam, lParam);
	}

	if(rebuild)
	{
		local::BuildHilbertPoints(order, rc, points);
		InvalidateRect(hwnd, nullptr, FALSE);
	}

	return ret;
}

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow)
{
	const WNDCLASSEXW wc
	{
		.cbSize{sizeof(WNDCLASSEX)},
		.style{CS_HREDRAW | CS_VREDRAW},
		.lpfnWndProc{glob::WinProc},
		.cbClsExtra{},
		.cbWndExtra{},
		.hInstance{hInstance},
		.hIcon{LoadIconW(nullptr, IDI_APPLICATION)},
		.hCursor{LoadCursorW(nullptr, IDC_ARROW)},
		.hbrBackground{static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))},
		.lpszMenuName{nullptr},
		.lpszClassName{L"HilbertCurveWindow"},
		.hIconSm{nullptr}
	};
	const auto reg(RegisterClassExW(&wc));

	if(!reg)
	{
		return EXIT_FAILURE;
	}

	const DWORD style(WS_OVERLAPPEDWINDOW);
	const DWORD exstyle{};
	wta::iPoint_t dimensions(900);
	wta::Rectangle_t rect(wta::iPoint_t(), dimensions);
	auto rc(rect.getRECT());

	AdjustWindowRectEx(&rc, style, FALSE, exstyle);
	dimensions = {rc.right, rc.bottom};

	auto hwnd(CreateWindowExW(exstyle, wc.lpszClassName, L"Hilbert Curve", style, CW_USEDEFAULT, CW_USEDEFAULT,
		dimensions.getx(), dimensions.gety(), nullptr, nullptr, hInstance, nullptr));

	if(!hwnd)
	{
		return EXIT_FAILURE;
	}

	ShowWindow(hwnd, nCmdShow);
	UpdateWindow(hwnd);

	MSG msg{};

	while(GetMessageW(&msg, nullptr, 0, 0))
	{
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}

	return static_cast<int>(msg.wParam);
}
