{ pkgs ? import <nixpkgs> {} }:

pkgs.mkShell {
  buildInputs = with pkgs; [
    arduino-cli  # Ядро, используется для компиляции и прошивки
    gnumake      # Предоставляет команду make
    picocom      # Рекомендуется: последовательный терминал для отладки
  ];

  shellHook = ''
    echo "==> Arduino CLI: $(arduino-cli version)"
    echo "==> Make: $(make --version | head -n1)"
    echo "Подсказка: перед первым использованием не забудьте выполнить 'arduino-cli core update-index'"
    echo "      и 'arduino-cli core install arduino:avr' для установки ядра AVR."
  '';
}
