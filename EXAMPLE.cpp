//
// Created by andrewd on 01.12.2026.
//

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
      auto app = CatchEvent(renderer, [&](Event const& e) {
          if (e == Event::Character('q')) { screen.Exit(); return true; }
          return false;
      });

      screen.Loop(app);  // блокирует поток, пока не вызовут Exit()
  }