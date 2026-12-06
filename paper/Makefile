.PHONY: all figures clean

DRAWIO ?= drawio
FIGURES := $(patsubst %.drawio,%.pdf,$(wildcard figures/*.drawio))

all:
	mkdir -p build
	pdflatex -interaction=nonstopmode -halt-on-error -output-directory=build main.tex > build/pass1.stdout
	cd build && BIBINPUTS=..: bibtex main > bibtex.stdout
	pdflatex -interaction=nonstopmode -halt-on-error -output-directory=build main.tex > build/pass2.stdout
	pdflatex -interaction=nonstopmode -halt-on-error -output-directory=build main.tex > build/pass3.stdout

# Regenerate the .drawio sources from scripts/ and export them to PDF.
figures:
	for s in ../scripts/make_*_drawio.py; do python3 $$s; done
	$(MAKE) $(FIGURES)

figures/%.pdf: figures/%.drawio
	cd figures && $(DRAWIO) -x -f pdf --crop -o $*.pdf $*.drawio

clean:
	rm -rf build
