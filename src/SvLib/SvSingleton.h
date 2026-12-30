/*
Project "SvLib common library."
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev

Internet
  www.SalixEDA.org

Description
  Singleton pattern

  We make constructor for some class private but public svInstance fuction which contains
  and return single pointer to class object

  class SomeClass {
      //SomeClass constructor is private to disable create class object outside svInstance function
      SomeClass() {}
    public:
      //Singleton function
      inline static SomeClass *instance() { static SomeClass obj; return &obj; }
    };

History
  24.08.2022 Append SV_SINGLETON macro to simplify singleton declaration
             Refactor singleton as object and object ptr
  17.03.2023 v1 Append version macro
  27.08.2024 v2 Fix error: function template is wrong way
  23.12.2026 v3 Fix error: Add inline to static instance() definition to ensure a single application instance
*/
#ifndef SVSINGLETON_H
#define SVSINGLETON_H

#define SV_SINGLETON_VERSION 3

#define SV_SINGLETON( SomeClass ) inline static SomeClass *instance() { static SomeClass obj; return &obj; }

#endif // SVSINGLETON_H
