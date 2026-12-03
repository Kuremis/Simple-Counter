#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/screen.hpp>
#include <ftxui/component/component.hpp>
#include <string>
#include "ftxui/component/screen_interactive.hpp"

using namespace ftxui;

/*int main() {
  int counter = 0;
    int y = 200;

  // Важно: bold/color/border возвращают НОВЫЙ Element.
  // Их нужно объединять через operator|, иначе результат теряется.
  Element document = text("моя утилита " + std::to_string(counter));
    bold(document);
      color(Color::Green);
  hyperlink("https://docs.github.com/ru/education/about-github-education/github-education-for-students/about-github-education-for-students");
  bgcolor(Color::Black);
      border(document);
    auto dec   = Button(" -1 ", [&] { --counter;}, ButtonOption::Animated());
    auto reset = Button(" Сброс ", [&] { counter = 0; });
    auto inc   = Button(" +1 ", [&] { ++counter; }, ButtonOption::Animated());
    auto buttons = Container::Horizontal({dec, reset, inc});
    auto screen = ScreenInteractive::FitComponent();
    Render(screen, document);
    screen.Print();

}
*/
/*
==============================================================================
  ШПАРГАЛКА FTXUI: простая программа-счётчик для понимания библиотеки
==============================================================================

  В FTXUI три уровня, и ниже видны все три:

    1) Element            — ЧТО рисуем: text, vbox, border, color... (дерево)
    2) Component          — на что можно нажать/переключиться: Button, Container
    3) ScreenInteractive  — главный цикл: рисовать -> ждать клавишу -> повторять

  Чтобы запустить этот пример: скопируй код ниже (без границ этого комментария)
  в отдельный .cpp и собери как отдельный target. Управление:
    Tab / стрелки — переключение фокуса
    Enter         — нажать кнопку
    q             — выход


  // ---------- Полный код примера ----------
  #include <ftxui/component/component.hpp>           // Button, Container, Renderer, CatchEvent
  #include <ftxui/component/screen_interactive.hpp>  // ScreenInteractive — главный цикл
  #include <ftxui/dom/elements.hpp>                  // text, vbox, border, color, separator...

  #include <string>

  using namespace ftxui;

  int main() {
      // Состояние живёт в main весь цикл; компоненты держат на него ССЫЛКУ (&counter),
      // поэтому его нельзя объявлять внутри лямбд или в короткоживущей функции.
      int counter = 0;

      // Уровень 3: цикл событий. FitComponent() = окно по размеру содержимого.
      auto screen = ScreenInteractive::FitComponent();

      // Уровень 2: компоненты. Лямбда захватывает counter по ссылке и меняет его.
      auto dec   = Button(" -1 ", [&] { --counter; }, ButtonOption::Animated());
      auto reset = Button(" Сброс ", [&] { counter = 0; });
      auto inc   = Button(" +1 ", [&] { ++counter; }, ButtonOption::Animated());

      // Порядок в контейнере = порядок обхода по Tab/стрелкам.
      auto buttons = Container::Horizontal({dec, reset, inc});

      // Уровень 1 + связка: Renderer(buttons, ...) рисует картинку,
      // но сохраняет интерактив детей (buttons), поэтому нажатия доходят до кнопок.
      auto renderer = Renderer(buttons, [&] {
          return vbox({
              text("Счётчик FTXUI") | bold | center,
              separator(),
              text("Значение: " + std::to_string(counter)) | center | color(Color::GreenLight),
              separator(),
              // У каждого компонента есть ->Render(): рисуем сами кнопки.
              hbox({dec->Render(), reset->Render(), inc->Render()}) | center,
              text("Tab/стрелки — выбор, Enter — нажать, q — выход") | dim | center,
          }) | border | center;
      });

      // Горячие клавиши. true = событие съедено, false = пусть идёт дальше по дереву.
      auto app = CatchEvent(renderer, [&](Event e) {
          if (e == Event::Character('q')) { screen.Exit(); return true; }
          return false;
      });

      screen.Loop(app);  // блокирует поток, пока не вызовут Exit()
  }


  // ---------- Что важно понять ----------
  //
  // 1) Element — это shared_ptr. Декораторы (bold/color/border) возвращают
  //    НОВЫЙ Element и НЕ меняют исходный. Поэтому:
  //        bold(document);        // ошибка: результат выброшен
  //        document = bold(document);  // правильно
  //        document | bold;       // тоже правильно (то же самое)
  //
  // 2) Renderer(buttons, fn) с первым аргументом-компонентом нужен, чтобы
  //    нажатия/фокус доходили до кнопок. Renderer(fn) без child — «мёртвая» картинка.
  //
  // 3) Enter — это Event::Return (НЕ Event::Enter). Печатные клавиши — Event::Character('x').
  //
  // 4) screen.Loop() блокирует поток. Менять состояние из другого потока —
  //    только через screen.Post(...).
  //
  // 5) Время жизни: переменные, на которые ссылаются компоненты (&counter,
  //    &selected, &labels), должны жить пока живёт screen.Loop(). Иначе UB.

==============================================================================
*/



int main()
{
    int counter = 0;

    auto dec = Button("Свась", [&] { --counter; }, ButtonOption::Animated(Color::BlueViolet));
    auto reset = Button("Сбросить свась", [&] {counter = 0;}, ButtonOption::Animated(Color::Black));
    auto svas = Button("Великая свась", [&] {++counter;}, ButtonOption::Animated(Color::Black));

    auto screen = ScreenInteractive::FitComponent();

    auto buttons = Container::Horizontal({dec,reset,svas});

    auto render = Renderer(buttons, [&] {
        return vbox({
            text("Счетчик связей") | bold | center,
            separator(),
            text("Значение: " + std::to_string(counter)),
            separator(),
            hbox({dec->Render(),reset->Render(),svas->Render()}) | center,
            text("Tab/стрелки — выбор, Enter — нажать, q — выход") | dim | center
    })  |border | center;
});

    auto app = CatchEvent(render, [&](Event const& e) {
          if (e == Event::Character('q')) { screen.Exit(); return true; }
          return false;
      });

    screen.Loop(app);
    return 0;
}

