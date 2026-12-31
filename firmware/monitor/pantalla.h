// LCD 1602 con adaptador I2C (SDA GPIO21, SCL GPIO22).
// Si el LCD no está o deja de responder, el nodo sigue midiendo igual: solo no se ve nada.
#pragma once
#include <Arduino.h>
#include "lcd_texto.h"

void pantallaBegin();                               // busca el LCD en el bus I2C y lo inicia
void pantallaSet(Riego r, const LcdDatos &datos);   // datos nuevos, después de cada lectura
void pantallaLoop();                                // llamar en cada vuelta de loop(): rota la línea de abajo
String pantallaEstado();                            // "LCD en 0x27" o "LCD no encontrado", para la página
