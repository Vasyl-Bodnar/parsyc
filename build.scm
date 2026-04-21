#! /usr/local/bin/guile -s
!#

(add-to-load-path ".")
(use-modules (buildlib))

(define (check-arg name) (memq #t (map (lambda (x) (equal? name x)) (command-line))))
(define release? (check-arg "release"))
(define install? (check-arg "install"))
(define clean? (check-arg "clean"))
(define compile? (not clean?))

(let ((config (configure #:exe-name "parsyc"
                         #:optimization (if release? "-O3" "-O0") #:debug (if release? "" "-g") #:strip release? #:derive (if release? '(NDEBUG) '()))))
  (compile-c config compile?)

  (install config install?)

  (clean config clean?))
