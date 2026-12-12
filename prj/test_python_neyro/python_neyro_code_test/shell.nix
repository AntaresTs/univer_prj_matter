{ pkgs ? import <nixpkgs> {} }:

let
    my-python-packages = ps: with ps; [
        numpy
        pandas
        torch
        torchvision
        scikit-learn
        matplotlib

        # Для работы с текстом
        transformers
        datasets
        tokenizers
        accelerate

#        requests
    ];
    my-python = pkgs.python3.withPackages my-python-packages;
in
    pkgs.mkShell {
        buildInputs = [
            my-python
        ];
    }
