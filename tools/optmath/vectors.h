#ifndef _VECTORS_H
#define _VECTORS_H

#include <cstdio>
#include <vector>
#include <initializer_list>

typedef double scalar;

class matrix;

class vector
{
  friend class matrix;

protected:

  std::vector<scalar> k;   // 2026-04 Port: war 'int dim; scalar* k' mit calloc/free

public:

  vector( int d=0               );
  vector( int d      , scalar* s);
  vector( int d      , scalar  s , ... );   // Altbestand; neu: vector({x,y,z})
  vector( std::initializer_list<scalar> il );
  vector( const vector& v        ) = default;
  ~vector(                       ) = default;

  friend vector operator *( scalar  s  , const vector& v );
  friend vector operator *( const vector& v  , scalar  s );
  friend vector operator /( const vector& v  , scalar  s );

  friend vector operator +( const vector& v1 , const vector& v2);
  friend vector operator -( const vector& v1 , const vector& v2);
  friend scalar operator *( const vector& v1 , const vector& v2);

  friend vector operator %( const vector& v1 , const vector& v2); // Kreuzprodukt

  scalar&       operator [](int i)       {return k[i];};
  const scalar& operator [](int i) const {return k[i];};

  vector& operator +=(const vector& v);
  vector& operator -=(const vector& v);
  vector& operator =(const vector& v) = default;

  bool    operator ==(const vector& v) const;
  bool    operator !=(const vector& v) const;


  scalar*       getdata()       {return k.data();};
  const scalar* getdata() const {return k.data();};
  int     getdim () const {return (int)k.size();};
  int     getrows() const {return 1  ;};
  int     getcols() const {return (int)k.size();};
  bool    is_usable() const { return !k.empty();};
  scalar  getsqr() const ;
  scalar  getabs() const ;
  vector  getuni() const ;

  ////////////////////////////////////////////////////////
  // new in optmath:

    vector(FILE* fp, int d=0);       // d==0 : dimension aus Datei lesen
                                     // d!=0 : das ist die Dimension

    int     read (FILE* fp, int d=0); // d==0 : dimension aus Datei lesen
                                      // d!=0 : das ist die Dimension

    int     write(FILE* fp, int dump=0) const ; // dump==0 : Dimension nicht mitschreiben
                                                // dump!=0 : doch

};
#endif
