#include <cmath>
#include <cstring>
#include <cassert>
#include <cstdlib>
#include <cstdarg>
#include "vectors.h"

// #define VECDEBUG

// Kon- und Destruktoren

vector::vector( int d )
{
  if (d>0) k.assign(d,0.0);   // d<=0: leerer Vektor wie frueher
}

vector::vector( int d , scalar* s )
{
  if ( (d>0) && (s!=0) ) k.assign(s, s+d);
}

vector::vector( int d , scalar s , ... )
{
  // Altbestand (1994); sicherer ist vector({x,y,z}) per initializer_list:
  // hier wird d vertraut, nicht der Anzahl der Argumente.
  // Port fix 2026: varargs live in registers on x86-64, not stacked
  // after 's'. The old p=&s memcpy hack only worked on 1994 stack ABIs.
  if (d<=0) return;
  k.assign(d,0.0);
  k[0]=s;
  {
    va_list ap;
    va_start(ap,s);
    for(int i=1;i<d;i++) k[i]=va_arg(ap,scalar);
    va_end(ap);
  }
}

vector::vector( std::initializer_list<scalar> il ) : k(il)
{
}

// friends

vector operator *( scalar s , const vector& v )
{
  vector local = v;

  for(int i=0;i<local.getdim();i++) local.k[i]*=s;
  return local;
}

vector operator *( const vector& v , scalar s )
{
  return s*v;
}

vector operator /( const vector& v , scalar s )
{
  vector local = v;

  for(int i=0;i<local.getdim();i++) local.k[i]/=s;
  return local;
}

vector operator +( const vector& v1 , const vector& v2)
{
  vector local = v1;

#ifdef VECDEBUG
  if (    (v1.getdim()==0) || (v2.getdim()==0)
      ||  (v1.getdim()!=v2.getdim())
      ) return local;
#endif

  for(int i=0;i<local.getdim();i++) local.k[i]+=v2.k[i];
  return local;
}

vector operator -( const vector& v1 , const vector& v2)
{
  vector local = v1;

#ifdef VECDEBUG
  if (    (v1.getdim()==0) || (v2.getdim()==0)
      ||  (v1.getdim()!=v2.getdim())
      ) return local;
#endif

  for(int i=0;i<local.getdim();i++) local.k[i]-=v2.k[i];
  return local;
}

scalar operator *( const vector& v1 , const vector& v2)
{
#ifdef VECDEBUG
  if (    (!v1.is_usable())||(!v2.is_usable())
      ||  (v1.getdim()!=v2.getdim())
      ) return 0;
#endif

  scalar local=0.0;
  for(int i=0;i<v1.getdim();i++) local+= v1.k[i]*v2.k[i];
  return local;
}

vector operator %( const vector& v1 , const vector& v2) // Kreuzprodukt
{
  vector local = v1;

#ifdef VECDEBUG
  if (    (v1.getdim()!=3) || (v2.getdim()!=3)
      ) return local;
#endif

  local.k[0]= v1.k[1]*v2.k[2] - v1.k[2]*v2.k[1];
  local.k[1]= v1.k[2]*v2.k[0] - v1.k[0]*v2.k[2];
  local.k[2]= v1.k[0]*v2.k[1] - v1.k[1]*v2.k[0];
  return local;
}

// Methoden

vector& vector::operator +=( const vector& v)
{
  for(int i=0;i<getdim();i++) k[i]+=v.k[i];
  return *this;
}

vector& vector::operator -=( const vector& v)
{
  for(int i=0;i<getdim();i++) k[i]-=v.k[i];
  return *this;
}

bool vector::operator ==( const vector& v) const
{
  if ( (!is_usable()) && (!v.is_usable()) ) return true;
#ifdef VECDEBUG
  if ( (!is_usable()) || (!v.is_usable()) || (getdim()!=v.getdim()) ) return false;
#endif
  bool eq=true;
  for(int i=0;i<getdim();i++) eq&= (k[i]==v.k[i]);
  return eq;
}

bool vector::operator !=( const vector& v) const
{
  return !(*this==v);
}

scalar vector::getsqr() const
{
#ifdef VECDEBUG
  if (!is_usable()) return 0.0;
#endif
  scalar sum=0.0;
  for(int i=0;i<getdim();i++) sum+=k[i]*k[i];
  return sum;
}

scalar vector::getabs() const
{
  return sqrt( getsqr() );
}

vector vector::getuni() const
{
  vector local(getdim());

  scalar abs=getabs();
  if (abs==0.0) return local;

  for(int i=0;i<getdim();i++) local.k[i]=k[i]/abs;
  return local;
}

////////////////////////////////////////////////////////
// new in optmath:

vector::vector(FILE* fp, int d)   // d==0 : dimension aus Datei lesen
{
  if ( read(fp,d) ) *this=vector(0);
}

int vector::read(FILE* fp, int d) // d==0 : dimension aus Datei lesen
{
  int fields=0;

  if (d==0)
    {
      fields=fscanf(fp," %d",&d);   // Port fix: war "%u" auf int
      if (fields!=1) return 1;
      fields=0;
    }

  *this=vector(d);
  if ( (d==0) || k.empty() ) return 1;

  for(int i=0;i<d;i++) fields+=fscanf(fp," %lg", &k[i]);
  fscanf(fp," \n");
  return ((fields!=d) || !is_usable() );
}

int vector::write(FILE* fp, int dump) const   // dump==0 : Dimension nicht mitschreiben
{
  if( dump ) fprintf(fp," %d",getdim());
  for(int i=0;i<getdim();i++) fprintf(fp," %22.20g", k[i]);
  fprintf(fp," \n");
  return 0;
}
