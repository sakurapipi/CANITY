#ifndef CANITY_FIELD_P4_H
#define CANITY_FIELD_P4_H

/* Orders never own progression, doors or circuit state. */
enum { FIELD_P4_BYTES = (20 + 24*12)*4 };
void FieldP4Begin(int rebuild);
void FieldP4Relay(int index);
void FieldP4Stone(int index);
void FieldP5ChainContact(int index);
void FieldP4Contact(int index);
void FieldP4Seal(void);
void FieldP4CollapseAccepted(void);
void FieldP4Finish(int survived);
int FieldP4Save(unsigned char *out);
void FieldP4Load(const unsigned char *bytes,unsigned size);
int FieldP4Target(int index);
int FieldP4Marker(float *x,float *y);
int FieldP4Caption(char *out,int cap,int expanded);
int FieldP4Receipt(char *out,int cap);
int FieldP4Resolved(void);
#endif
