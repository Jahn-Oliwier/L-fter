
 /*
 *  PWM-FREQUENZ (Timer0):
 *  f_PWM = f_CPU / (Prescaler * 256)
 *        = 16.000.000 / (64 * 256)
 *        = 976 Hz
 *
 *  TIMER1 PRELOAD (0,5-Sekunden-Überlauf):
 *  f_Timer1 = 16.000.000 / 256 = 62.500 Hz
 *  Ticks für 0,5 s = 62.500 / 2 = 31.250
 *  Preload = 65.536 - 31.250 = 34.286
 * ============================================================
 */

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <Arduino.h>


#define TIMER1_PRELOAD   34286   
#define TIMEOUT_OVERFLOWS  30    
#define ENTPRELL_MS        20    


const uint8_t PWM_STUFEN[5] = { 0, 64, 128, 191, 255 };


volatile uint8_t taster_auf_flag = 0;  /* gesetzt von ISR INT0 */
volatile uint8_t taster_ab_flag  = 0;  /* gesetzt von ISR INT1 */

uint8_t  stufe            = 0;  /* aktuelle Geschwindigkeitsstufe 0-4 */
uint8_t  overflow_zaehler = 0;  /*Timer1*/

void gpio_init(void);
void timer0_pwm_init(void);
void timer1_init(void);
void interrupt_init(void);
void update_leds(void);
void reset_timeout(void);
void set_speed(uint8_t neue_stufe);


int main(void)
{
    Serial.begin(9600);
    gpio_init();
    timer0_pwm_init();
    timer1_init();
    interrupt_init();
    sei();   

    while (1)
    {
      
        if (taster_auf_flag)
        {
            taster_auf_flag = 0;
            _delay_ms(ENTPRELL_MS);                  /* Entprellen*/
            if (!(PIND & (1 << PD2)))                /* Taster noch gedrückt?*/
            {
                    if (stufe < 4)
                    set_speed(stufe + 1);
                    Serial.print(stufe);
                    Serial.print("\n");
                reset_timeout();
                while (!(PIND & (1 << PD2)));        /* warten bis losgelassen*/
                _delay_ms(ENTPRELL_MS);              /* Entprellen*/
            }
        }

        if (taster_ab_flag)
        {
            taster_ab_flag = 0;
            _delay_ms(ENTPRELL_MS);
            if (!(PIND & (1 << PD3)))
            {
                    if (stufe > 0)
                    set_speed(stufe - 1);
                    Serial.print(stufe);
                    Serial.print("\n");
                reset_timeout();
                while (!(PIND & (1 << PD3)));
                _delay_ms(ENTPRELL_MS);
            }
        }

        /* ── TIMER1 ÜBERLAUF (alle 0,5 s) ── */
        if (TIFR1 & (1 << TOV1))
        {
            TIFR1 = (1 << TOV1);        /* Flag löschen*/
            TCNT1 = TIMER1_PRELOAD;     /* Zähler neu laden*/

            overflow_zaehler++;

            /* LED_WARNUNG toggeln solange Lüfter aus */
            if (stufe == 0)
                PORTB ^= (1 << PB1);

            /* Nach 30 Überläufen (= 15 s) Timeout auslösen */
            if (overflow_zaehler >= TIMEOUT_OVERFLOWS && stufe > 0)
            {
                set_speed(0);           /* Lüfter aus*/
        }
    }
}
}

void gpio_init(void)
{
    /* PD2, PD3: Eingang mit Pull-up (Taster) */
    DDRD  &= ~(1 << PD2);  /* Richtung: Eingang */
    DDRD  &= ~(1 << PD3);  /* Richtung: Eingang */
    PORTD |=  (1 << PD2);  /* Pull-up aktivieren */
    PORTD |=  (1 << PD3);  /* Pull-up aktivieren */

    /* PD5: Ausgang (OC0B, PWM für Lüfter) */
    DDRD  |=  (1 << PD5);


    DDRB  |=  (1 << PB0);
    DDRB  |=  (1 << PB1);

    /* Alle Ausgänge anfangs aus */
    PORTB &= ~(1 << PB0);
    PORTB &= ~(1 << PB1);
}

void timer0_pwm_init(void)
{

    TCCR0A = (1 << WGM01) | (1 << WGM00)   /* Fast-PWM             */
           | (1 << COM0B1);                 /* Non-inverting OC0B   */

    /* Prescaler 64 (CS01, CS00) */
    TCCR0B = (1 << CS01) | (1 << CS00);

    OCR0B  = 0;  /* Lüfter aus (Duty Cycle 0 %) */
}

/* 
 *  TIMER1 – Normal-Mode, Prescaler 256, Preload 34286
 *  Erzeugt alle 0,5 Sekunden einen Überlauf (TOV1-Flag)
 */
void timer1_init(void)
{
    TCCR1A = 0;                    /* Normal-Mode, keine PWM-Ausgabe  */
    TCCR1B = (1 << CS12);          /* Prescaler 256                   */
    TCNT1  = TIMER1_PRELOAD;       /* Startwert setzen                */
    TIFR1  = (1 << TOV1);          /* eventuelles altes Flag löschen  */
}


void interrupt_init(void)
{
    /* Fallende Flanke für INT0: ISC01=1, ISC00=0 */
    /* Fallende Flanke für INT1: ISC11=1, ISC10=0 */
    EICRA = (1 << ISC01) | (1 << ISC11);

    /* INT0 und INT1 freigeben */
    EIMSK = (1 << INT0) | (1 << INT1);
}



ISR(INT0_vect)
{
    taster_auf_flag = 1;
}


ISR(INT1_vect)
{
    taster_ab_flag = 1;
}

void update_leds(void)
{
    if (stufe > 0)
        PORTB |=  (1 << PB0);   
    else
        PORTB &= ~(1 << PB0);   
}


void reset_timeout(void)
{
    overflow_zaehler = 0;
    TCNT1            = TIMER1_PRELOAD;
    PORTB           &= ~(1 << PB1);   /* LED_WARNUNG aus */
}


void set_speed(uint8_t neue_stufe)
{
    if (neue_stufe > 4) neue_stufe = 4;   /* Sicherheitscheck */
    stufe  = neue_stufe;
    OCR0B  = PWM_STUFEN[stufe];           /* PWM-Wert setzen  */
    update_leds();
}


